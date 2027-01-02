# Handoff: the state of the Perfect Dark mods

For a Claude Code session that starts with no memory of this project (a new machine, a fresh
clone). Snapshot of 2026-12-24, `dev` at 14f52d3 (PRs #44 and #45).

**How to use this file**
- `CLAUDE.md` has the workflow rules and wins over this file. This file has the state, the map of the code and the lessons.
- Read sections 1-6 once. Use sections 7-11 as lookup tables. Don't read the big docs whole; grep them:
  - `docs/research/re-findings.md`: every guest address and struct offset we know.
  - `docs/research/custom-weapons.md` (100 KB): one section per weapon, `grep -n '^## '` first.
- Check a claim against the code before building on it: names and line numbers move.
- When something here becomes wrong, fix it in the same PR. It is how the next machine learns about it.

## 1. Where things stand

| Item | State | Next action |
|---|---|---|
| `dev` | Everything merged, up to the Charge Dart Rifle (PR #48), the weapon visuals (PR #49), the Warden (PR #50), the PSG (PR #51), the Arclight MKII ("Thunder Fence" in the code, PR #52), the Scorpion (PR #54), the Pulsar DD-4E (PR #55), the custom ammo crates and their respawn fix (PRs #56, #57), the Charge Dart Rifle's charge text and blur (PR #58), the small glitches (PR #59), free play and its fixes (PRs #60, #63), the Hydra (PR #61) and the new looks of the Demolition Bow, Swap Mine, Drone and Longshot (PR #64). Their model files aren't in git: copy them, or run the `tools/models/make_*.py` scripts | Ask the user what is next (`TODO.md`); new mods branch from `dev` |
| Tower map (branch `tower`, 11 commits not in `dev`) | Parked by the user, playable. Holds fixes to the map tools that `dev` lacks (section 9, Maps) | Only if the user resumes it |
| Remote Turret (branch `remote-turret`, 7 commits not in `dev`) | On hold: engine limits on sloped surfaces | Only if the user resumes it |
| Friends release | `0.9.1-mods.6` sent 2026-12-27 and played online with friends. `0.9.1-mods.7` built 2026-12-29 (branch `friends-release-7`): everything in `dev`, with Gemini on again and the Toxious N5; the user's join test passed the same day. `0.9.1-mods.8` built 2027-01-01, rebuilt 2027-01-02 (branch `friends-release-8`): `dev` up to PR #90 and the Plasma Rifle's glass fix, with the Argos R1, CI Rogue, Hunter, Plasma Rifle, the Shredder's second model and the new ragdolls; the shared ammo, the shot spread; the maps are mods.7's. The user's join test of the first build passed | PR #87 to `dev`; a join test of the rebuilt ZIP |

## 2. Setting up another machine

Build steps are in `README.md` "For Developers". Clone the **fork**, not the upstream repository the README names:

```powershell
git -c core.longpaths=true clone --recurse-submodules --shallow-submodules https://github.com/alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp.git pd
```

`gh pr create` on a fork defaults to the parent: always pass `--repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev`.

**Paths that are the main PC's.** On another machine these scripts stop or look in the wrong place:

| Where | Path it expects |
|---|---|
| `tools/Make-FriendsRelease.ps1` | `$vcvars` = `F:\Workspace\VisualStudio\BuildTools\VC\Auxiliary\Build\vcvars64.bat` (stops if missing). `Build-AndTest.ps1` tries it too, then finds Visual Studio with `vswhere` |
| `tools/Copy-TestCopies.ps1`, `tools/Run-TestCopies.ps1` | clients in `<workspace>\pd-clients\`, for a checkout in `<workspace>\git\pd`. Another layout: give `-Clients` to Build-AndTest, `-Targets` to Copy, `-Folders host,c1,c2` to Run |
| `tools/models/pdunpack/build.bat` | `F:\Workspace\LLVM\bin\clang.exe` |
| `tools/maps/*.py`, `tools/faces/*.py`, `tools/models/*` | `F:/Workspace/pd-unpack` (mostly an argument), Blender in `F:\Apps\Blender Foundation\Blender 5.2` |
| Monitors | The main clone's copies open on monitor 1, a worktree's on monitor 2 (`Run-TestCopies.ps1`). With one monitor, give `-Monitors 1` |

The LLVM installer doesn't put `C:\Program Files\LLVM\bin` on the PATH: add it, the presets call plain `clang`.
With little RAM (the second PC has 6 GB), set `$env:CMAKE_BUILD_PARALLEL_LEVEL = 3` before a build.

On the second PC: Blender 5.2 is `D:\Apps\blender-5.2.6-windows-x64\blender.exe` (portable), the model work folders are in `D:\Workspace\pd-models`, and `tools/models/pdunpack/build.bat` builds pdunpack with the `clang` on the PATH when Visual Studio's isn't found.

Prefer passing arguments. If a script must change, make it look for both paths, so the main PC keeps working.

**Not in git, so a clone doesn't have it:**

| What | Needed for | How to get it |
|---|---|---|
| `game/` (the user's own extracted package, 272 MB) | building at all (`default.xex`) and running | **Best: copy the main PC's `game/` folder**, it includes the next two rows. Otherwise `tools/Extract-STFS.ps1` |
| `game/DataFiles/override/` | custom weapon models, faces, outfits | in the copy; or `resources\modpack` of the mods.7 friends ZIP; or run the `tools/models/make_*.py --install` scripts (need `pd-unpack`, some need Blender). Faces can't be rebuilt from git |
| `game/DataFiles/custom_maps/` (`atrium`, `spires`) | custom arenas | in the copy; or `tools/maps/export.py` (README there) |
| `generated/` | building | the codegen step |
| `pd-unpack/` (797 MB) | model, map and face tools | `tools/models/README.md`, "pdunpack" commands |
| `tools/re/out/` (`image.bin`, `asm.txt`) | finding addresses | `tools/re/README.md` (needs `cryptography`) |
| N64 decomp | names and logic of the game | `git clone --depth 1 https://github.com/n64decomp/perfect_dark`, outside this repo, read only |
| `perfect_dark.toml` of each test copy | running | below |

A dev build reads `perfect_dark.toml` beside the exe. Useful minimum:

```toml
gpu_plugin = "xenos"        # without it a dev build stays black (Plume, the renderer, runs on top of it)
license_mask = 1            # without it the game is a trial: no Advanced Setup, scripts stop there
pd_file_override = true     # custom models, faces, outfits; every copy needs it
pd_unlock_all_multiplayer = true
pd_dev_hotkeys = true       # F3 = dump the open menu to the log
net_private_match = true
net_player_name = "Zqhost"      # clients: Zqclient, Zqclient2 (the scripts use these names)
net_address = "127.0.0.1"       # clients: 127.0.0.2, 127.0.0.3, plus net_join_address = "127.0.0.1"
                                # the worktree: host 127.0.0.4, clients .5 and .6 joining 127.0.0.4
```

Also: `out\build\win-amd64-release\assets` must be a junction to `game\`. Copy-TestCopies makes the clients' own.

**Without the game files** you can still do research, plans, docs, Python tools and code edits, but not build or test. Say so plainly, and don't push untested game code as finished.

## 3. How the port and the mods fit together

The Xbox 360 game was translated to C++ (`generated/`, never edited, never committed). Guest memory is big-endian. Mods act in three ways:
1. **Midasm hooks**: `perfect_dark_config.toml` (about 320) names a guest address and a C++ function in `src/perfect_dark_hooks.cpp`, usually a thin wrapper around a `Pd...` function in `src/main.cpp`.
2. **Guest memory patches** at startup or per frame: weapon definitions, menu lists, tables. Lists that grow are copied to new guest memory and the pointer is changed.
3. **Loose files** replacing packed ones (`pd_file_override`).

| File | What it holds |
|---|---|
| `src/main.cpp` (9.8k lines) | the settings (`REXCVAR_DEFINE_*`), most mods' glue code, per-match and per-frame ticks |
| `src/perfect_dark_app.h` (13k lines) | menus, HUD overlays (ImGui), keyboard/mouse, the test pipe |
| `src/pd_<mod>.h` | one mod each: constants, rules, network packing, helpers; a header comment explains it |
| `src/pd_custom_weapons.h` | the weapon registry `kList` and how a borrowed weapon number becomes a gun |
| `src/pd_weapon_settings.h` | every mod setting: text, `[host]` flag, F8 panel row. Written to `mod_settings.toml` |
| `src/pd_weapon_tuning.h` | power / fire rate / clip for each custom gun; copies a gun's function or ammo so the vanilla gun keeps its own |
| `src/pd_player.h`, `src/pd_chr.h` | players (position, give, teleport, look) and simulants |
| `src/pd_net_msg.h` | custom messages between PCs |
| `src/pd_native_gpu.cpp` | the Plume renderer (D3D12 default, Vulkan never tested with the mods) |
| `tools/debug-bank/` | removed `TEMP_*` debug code and old scenarios, by mod: look here before writing a probe |

### Hook recipes
- **After editing the toml**, codegen must run (Build-AndTest does it when the toml is newer).
- **A new checkout or worktree needs two configures.** The first one runs before `generated/` exists, so its link step fails; run `Build-AndTest.ps1 -Configure` again.
- **One hook per address.** Codegen silently keeps the later of two. Grep the toml for the address first.
- **Pass** a check: `bool` hook + `jump_address_on_true` to the accepted path; no register changes. Safest.
- **AsBase**: the hook replaces the compared register with the base weapon's number. Only where the register is dead afterwards.
- Look for every form of a range check (`cmpwi 34`, `35`, `36`), and for inlined copies of small getters.
- `HookContext()` is the guest *thread's* registers. A hook that can be reached from inside our own native call must take its registers as arguments (`registers = [...]`), or it reads stale ones.
- Calling a game function whose call chain reaches one of our hooks: use the thread's REAL context and save/restore it, not a `PPCContext call = ctx` copy.
- A float argument uses up a GPR slot: with f1 as the 2nd argument, the next integer is r5.
- Find a hook address with `tools/re/fnaddr.py asm.txt sub_X --grep ... --ctx N`.

## 4. How netplay behaves (what designs must respect)

- Combat Simulator online is **not lockstep**. Every PC runs the world and corrects positions from the others.
- **Each PC puts itself first**: player 0 / config 0 is always the local player. Never send player numbers; send gamertags (`pd_net_msg.h` `PutName`).
- **The shooter's PC decides gun damage.** Other PCs replay the shot (from the hand, slightly off), without damage. Player health and shield are only right on the victim's own PC (`player+228`).
- Melee runs `chr_damage` on both the attacker's and the victim's PC. Explosions hurt a player only on that player's own PC.
- The hit message carries no weapon number. It has a disarm bit and a 2-bit blur code; Chronos, Swap Mine and the sniper use unusual combinations as marks.
- **The host runs the simulants**; clients show puppets. At most 12 characters in all (engine limit).
- Bolts and mines get identical addresses on every PC. A thrown Laptop sentry's landing spot differs by 200-300 units.
- Three ways to send our own data:
  - `netplay::SetHostBlob` / `LatestHostBlob`: host to clients, at most 192 bytes per key, for rules and settings. Version byte first.
  - `pd::netmsg::Send(channel, bytes)`: any PC to all others, for events (200 bytes tested). Must be safe to apply twice.
  - Letting every PC compute the same thing from a seed (weapon respawns, Shredder shards).
- Everyone needs the same build. Nothing checks it; override files only log a warning.

## 5. The test loop

The commands, the script language and the scenarios are in `tools/test-scripts/README.md`. What it doesn't stress:

1. **Before anything**, list running copies with start times (`Get-Process perfect_dark | select Id,StartTime,Path`). A copy you didn't start is the user playing: don't close it, don't start or build, ask. The main clone and the worktree have their own addresses, so both sets can run at once.
2. Build only: `powershell -NoProfile -ExecutionPolicy Bypass -File tools/Build-AndTest.ps1 -NoRun`. Never a bare `cmake --build` in a shell without vcvars: it can rewrite the ninja rules and then fail oddly (`-Configure -NoRun` repairs it). The `.bat` pauses on failure: feed it `</dev/null`.
3. Run detached, then wait on the **new** log with a bounded loop for `END`, `FAILED` or `crash`. Logs: `<copy>\logs\perfect_dark_NNN.log`. Read the client logs too: some crashes only happen there.
4. Close only the copies you started, by the process ids `Run-TestCopies.ps1` prints, then report.
5. Automated tests: `-MuteAll`. Hands-on: `-Mute` (the host keeps its sound). Simulants, arenas and weapons for hands-on tests: `CLAUDE.md`, "Hands-on tests".
6. Hands-on tests get a `<name>-handson` scenario that ends at the start of the match. Run it once yourself first.
7. **Never capture the desktop.** Use the script's `shot`. It shows the game frame only, without ImGui (HUD tags, F8/F9 panels, countdowns): check those through log lines and leave their look to the user.
8. The F8/F9 panels save the toml when they close, and the copies hold the user's own tuning: back the tomls up around such a run.
9. After a change to a weapon or to anything between matches, let free play try it: `python tools/freeplay/run.py --matches 6 --chain 6 --seconds 60 --weapons 0x46,0x4A` (about 10 minutes; README, "Free play"). A new weapon needs a playbook in `pd_autopilot_weapons.h`, its number in `run.py` and `analyze.py`, and its things in the world counted in `PdRecorderTick`.

Script traps: `btn y` next weapon, `btn b` previous, `btn rb` switches function (or detonates), `btn x` reload, `btn a` use. The first switch after `give` is ignored. `give` before `equip`, or the HUD says "Unarmed". `stick` blocks the script while it lasts and a player pushing on a door blocks it. Don't press Start until about 12 s after a death. Fire rockets away from walls. `cvar` takes one word and no hex. Test arena is Felicity (stage 0x43); its best clear line is the room 15 corridor (z -1035).

## 6. Working with the user

- They learn from the code: simple code, comments on the hard parts. They often ask what a C++ construct does; explain it plainly.
- Say which claims are verified (image, log, test) and which are guesses. If they report something that contradicts you, re-check the data.
- Weapon design is **theirs, or done together from mechanics**. A whole concept from Claude alone failed once on theme (the Cuckoo: "too silly"); Gemini, also Claude's, worked. Serious tone, readable effects, textures matter most, and hitting must feel rewarding.
- For a small side request, look for an existing setting first. If it needs new code, say what it takes and ask.
- Usual rhythm: plan in `docs/plans/<mod>.md` -> their approval -> steps, each committed after its scripted test -> one hands-on at the end -> fixes -> cleanup (`TEMP_*` to the debug bank, dev scenarios too) -> PR to `dev`. Whether Claude may run copies without asking is agreed per mod; for a new mod, ask.
- Never touch the upstream repository. **The fork is public**: no game data, photos, face files, names of the people in the faces, or friends' details in git, PRs or commit messages.
- New visual features default to Off or to the vanilla look.

## 7. IDs in use (check here before picking a new one)

**Custom weapons** (order in `kList` = table index and function bit; `pd_mp_weapons` takes the index):

| No. | Name | Index | Base | Name text | Files | Model | Textures | Rules blob |
|---|---|---|---|---|---|---|---|---|
| 0x51 | Demolition Bow (in the code: Detonator Crossbow) | 47 | 27 crossbow | 4CE6 | 310-315, bolt 316-317 | 0x1AF, bolt 0x1AC | D95-D97 | XBOW |
| 0x52 | Shredder (was the Carom LX) | 48 | 19 Shotgun | 4CE5 | 2A8-2AB | 0x116 | D24-D26, D28-D2D | SHRD |
| 0x44 | Chronos | 49 | 8 Magnum | 4CE3 | 27F-282 | 0x1A1 | D07, D09-D0A | SLOW |
| 0x4F | Stalker (in the code: Chameleon) | 50 | 3 silenced Falcon | 4CF0 | 283-286 | 0x19E | D0B | CHAM |
| 0x50 | Swap Mine | 51 | 34 remote mine | 4CE2 | 287-28A | 0x111 | D0D (free: D0F) | SWAP |
| 0x42 | Longshot (sniper) | 52 | 21 sniper | 4CE1 | 28B-28E | 0x19F | D11 (free: D12) | SNIP |
| 0x43 | Phantom | 53 | 24 Rocket Launcher | 4CDC | 28F-292 | 0x1A4 | D13, D16-D17, D50-D83 (fire), D8A-D8B (spirit) | PHNT |
| 0x46 | Drone | 54 | 25 Slayer | 4CDE | 271-276, 299-29A | 0x1B1 | D18-D19, D1C (free: D1A-D1B) | DRNE |
| 0x47 | Gemini | 55 | 7 Phoenix | 4CE4 | 29B-29E | 0x1B5 | D1D | GEMI |
| 0x48 | Charge Dart Rifle | 56 | 8 DY357 (body: 22 FarSight) | 4CE9 | 2C0-2C3 | 0x1B8 | D84-D87 | DART |
| 0x49 | Warden (in the code: Riposte) | 57 | 16 K7 Avenger | 4CEF | 2C4-2C7 | 0x1B9 | D88-D89 | RIPO |
| 0x4A | PSG | 58 | 8 DY357 (body: 20 Reaper) | 4CC8 | 2C8-2CB | 0x1BA | D8C-D8F | PSGN |
| 0x4B | Arclight MKII (in the code: Thunder Fence) | 59 | 8 DY357 (body: 23 Devastator) | 4CCC | 2CC-2CF | 0x1A8 | D90-D91 | FENC |
| 0x4C | Scorpion | 60 | 8 DY357 (body: 24 Rocket Launcher) | 4CD0 | 2B0-2B3 | 0x1B0 | D92-D93 (green), D02-D03 (blue) | SCRP |
| 0x4E | Pulsar DD-4E | 61 | 8 DY357 (body: 13 RC-P120) | 4CC4 | 2B4-2B7 | 0x1A7 | D98-D9C, D9E-D9F | PLSR |
| 0x4D | Hydra | 62 | 8 DY357 (body: 12 Callisto) | 4CC0 | 2B8-2BB | 0x1AB | D94 | HYDR |
| 0x39 | Toxious N5 (`pd_gas.h`) | 63 | 8 DY357 (body: 18 SuperDragon, both ammos) | 4C3F | 2BC-2BF | 0x1B7 | D9D, F83-F92, D32-D3C | GASM |
| 0x3A | Argos R1 (`pd_argos.h`) | 64 | 8 DY357 (body: 28 Tranquilizer) | 4C42-4C44, 4C48 | 318-31B | 0x1B4 | F9B (gun), F9C (spider) | ARGO |
| 0x3B | CI Rogue (`pd_hijack.h`, "Hijack" in the code) | 65 | 8 DY357 (body: 11 Cyclone) | 4C40 | 31C-31F | 0x1A3 | F98 (blue lights), F99 (amber) | HIJK |
| 0x3E | Hunter (`pd_beetle.h`, "Beetle" in the code) | 66 | 8 DY357 (body: 6 Mauler) | 4C3E | 324-327 | 0x1A6 | F9F (gun), FA0 (beetle) | BEET |
| 0x3F | Plasma Rifle (`pd_plasma.h`, `pd_plasma_visor.h`) | 67 | 8 DY357 (body: 17 AR34) | 4CD9 | 328-32B | 0x1AD | FA1 (gun), FA2 (the same with dark green lights) | PLSM |
| 0x45 | Wraith Hands (not offered) | 68 | 26 knife | 4CDD | 295-298 | 0x1A2 | with the Phantom's | - |

- **Function bits:** the last free one is **shared** (`kSharedFuncBitWeapon`, `PdSharedBitTick`), used by the PSG, the Arclight MKII, the Scorpion, the Pulsar, the Hydra, the Toxious N5, the Argos R1, the CI Rogue, the Hunter and the Plasma Rifle. Every new weapon joins it with `true` at that place of its `kList` row.
- **Faces**: slot i uses files 2A0+2i / 2A1+2i and texture D20+i; slots 0-3 are taken. **Conflict:** slots 4 and 5 are the Shredder's files 2A8-2AB, and slots 4 and up run into its textures. Move one of them before adding a fifth face.
- **Outfits**: slot i uses files 2D0+2i, 2D1+2i, hands 2F0+2i, 2F1+2i, textures from D40; slots 0-3 are taken.
- **The Carom LX's old files** (277-27A, textures D02-D04) still sit in override folders and in mods.5: don't reuse them yet.
- **Remote Turret** (branch only): files 27B-27E, textures D05-D06, and the sniper's number and model.
- **Textures the stages draw can't be taken over either**, or that arena shows the weapon's picture (Grid's floor, 2026-12-29): between D00 and FFF they are D00, D76, DAA, DAE (Chicago: D00, DAA, DAE; Villa and Sewers: DAE; D76: a solo stage) and DA6-DA9 (Grid). D01 is only in a solo stage. Found by reading `textures` of every bg file with `tools/maps/pdmap/bg.py`; a log of one arena is not enough.
- **Resident textures can't be taken over**: D42, D72, D74, DA0-DA5, DB7-E9C (between D00 and FFF).
- **Function and other texts taken**: 4C3C-4C3E, 4C3F, 4C40, 4C42-4C45, 4C83, 4C87, 4C8A-4C93, 4CBA-4CBC, 4CBF, 4CC0-4CC2, 4CC4-4CC6, 4CC8-4CCE, 4CD0-4CD2, 4CD9-4CDB, 4CDF, 4CE0, 4CE7, 4CEA-4CEE, 4CF3-4CF6. (4CE8 is "Boost", which looks like the Combat Boost's: leave it.)
- **Shot spread** (`docs/plans/weapon-spread.md`): a function's +0x20 (f32), written each frame from the weapon's rules. Guns fired by our own code get it from `PdPlayerAim(..., true)` (`src/main.cpp`). A gun with the body of an automatic one that fires single shots spreads only a quarter as far, until it has aim settings of its own (`src/pd_riposte.h`).
- **Ammo types** (`src/pd_ammo.h`, `docs/plans/shared-ammo.md`): shared by several weapons: 0x08 Rockets (the game's: Rocket Launcher, Slayer, Phantom, Scorpion), 0x11 Flux Cells (Chronos, CI Rogue), 0x17 Canisters (Toxious N5, Argos R1), 0x1A Energy Cells (Charge Dart Rifle, Plasma Rifle, Hydra), 0x1B Plasma Cores (PSG, Arclight MKII, Pulsar). One weapon's only: 0x1C Gemini, 0x1D Drone, 0x1F Swap Mine. **Free: 0x10, 0x16, 0x18, 0x19, 0x1E, 0x20.** The Toxious N5's Igniter takes pistol rounds (type 1); the Hunter does without a type, by counting its beetles itself (`Supply` in `src/pd_beetle.h`). A crate has slots for types 1-19 only; a weapon with another type gets crates with `kCrateAsPickup` in its table entry (`src/pd_weapons.h`, `docs/plans/custom-ammo-crates.md`). Some types bring a weapon of the game with their pickup: check the list in `docs/research/re-findings.md` ("The weapon that comes with ammo") and add yours to `PdHookAmmoWithoutWeapon`.
- **Other blob keys**: WEAP, HCAP, STGE, MAPS, GUNM, SIMN, ATMO.
- **Message channels** (`pd_net_msg.h`): 1-6 kept for the parked mechanics, 7 Drone, 8 Gemini, 9 Shredder, 10 Charge Dart Rifle, 11 Riposte, 12 PSG, 13 Thunder Fence, 14 Scorpion, 15 Pulsar, 16 Hydra, 17 Swap Mine, 18 Toxious N5, 19 Demolition Bow, 20 Argos R1, 21 CI Rogue, 23 Hunter, 24 Plasma Rifle (22: the Shrike, on its branch).
- **Rows of the game's explosion table taken**: 5 Argos R1, 10 Toxious N5, 15 Pulsar, 19 Scorpion, 20 Detonator, 24 Plasma Rifle.
- **Map slots**: Atrium stage 0x3A, Spires 0x3E; free: 0x3F, 0x40, 0x46, 0x48-0x4B. Don't use 0x24, 0x2B, 0x36, 0x4C.
- **Keys**: F3 menu dump (dev), F8 mod menu, F9 arena modifiers, F12 screenshot, K held = give up, P in a Character dialog = pick a face donor.

## 8. What has been built

All merged into `dev`. "Bank" = its debug code is in `tools/debug-bank/`.

| Mod (PR) | In short | Code; details |
|---|---|---|
| Crates of custom ammo | the five weapons with their own ammo get ammo crates | `pd_weapons.h` (`kCrateAsPickup`); `docs/plans/custom-ammo-crates.md` |
| Weapon slots (#1) | 16 slots, pickups respawn as another weapon of the match, Weapons menu rows | `pd_weapons.h`; bank |
| Small fixes of the game itself | the view no longer sinks while running; Felicity's sliding door no longer flickers through its wall | `pd_game_fixes.h`; bank |
| Handicaps (#2, #17) | per player, online, 25-step sliders; optional N64 poison | `pd_handicap.h`; bank |
| Solo stages (#3, #36) | Villa, Chicago, Area 51, Carrington Institute as arenas (built from the solo setup) | `pd_stages.h`, `pd_stage_layouts.h` |
| Test pipeline (#4) | scripted copies | `tools/test-scripts/` |
| Free play | an autopilot plays the three copies by themselves, many matches in a row, and a script compares what each copy saw | `pd_autopilot.h`, `pd_autopilot_weapons.h`, `pd_flight_recorder.h`; `tools/freeplay/`; `docs/plans/free-play.md`; what it found: `docs/research/free-play-findings.md` |
| Demolition Bow (Detonator Crossbow in the code, #5), Carom LX (#7, #9; replaced by the Shredder, #45), Chronos (#11), Chameleon (#12), Swap Mine (#20), Longshot (#22), Phantom (#35), Drone (#39), Gemini (#43), Shredder (#45), Charge Dart Rifle (#48), Warden (`pd_riposte.h`), PSG, Arclight MKII (`pd_fence.h`), Scorpion, Pulsar DD-4E (`pd_pulsar.h`), Hydra, Toxious N5 (`pd_gas.h`), Argos R1 (`pd_argos.h`), CI Rogue (`pd_hijack.h`), Hunter (`pd_beetle.h`), Plasma Rifle (`pd_plasma.h`) | custom weapons | own header each; `docs/research/custom-weapons.md`; plans for the last fourteen. New looks for Chronos, the Chameleon (now the Stalker) and the Phantom: `docs/plans/weapon-visuals.md`; for the Demolition Bow, the Swap Mine, the Drone and the Longshot: `docs/plans/last-looks.md`; for the Shredder, with a drum and a front that code moves: `docs/plans/shredder.md` |
| Custom gun models (#8) | Blender to game, loose files, texture slots | `pd_file_override.h`; `docs/research/gun-models.md`, `tools/models/README.md` |
| Friends release (#13, #23, #26, #42, #68) | private ZIP, updates off, MODS page | `packaging/`; `docs/friends-release*.md` |
| Weapon fixes and tuning (#14), simulants use custom guns (#15) | | `pd_weapon_tuning.h`, `pd_chr.h` |
| Custom maps (#16, #18, #19) | Atrium, Spires; Python map scripts, Blender mockups | `pd_custom_maps.h`, `pd_map_mechanics.h`; `tools/maps/README.md`, `BLENDER.md` |
| Simulant behaviours (#21), inventory crash (#27), 8 simulants (#32) | retaliate, sidestep, retreat, lose track... | `pd_sims.h`, `pd_waypoints.h`; `docs/research/simulants.md` |
| Keep gun function (#25), aim sensitivity (#28) | small comforts | plans |
| Ragdolls (#30, reworked in #81) | cosmetic, each PC its own; rigid bodies with joint limits | `pd_ragdoll_physics.h`, `pd_ragdoll.h`; `docs/plans/ragdoll-rework.md`; `tools/ragdoll-lab/` runs it without the game |
| Mod menu (#31), `mod_settings.toml` (#41) | F8 panel; settings file replaced by each release | `pd_mod_menu.h`, `pd_weapon_settings.h` |
| Character customization (#33), faces and outfits (#34), voice fix (#38) | any head on any body, simulant profiles and roster, photo faces, new outfits | `pd_characters.h`, `pd_sim_profiles.h`, `pd_sim_roster.h`, `pd_perfect_heads.h`, `pd_outfits.h`; `tools/faces`, `tools/outfits` |
| Atmospheres (#36), lighting (#40) | Dusk/Night/Blackout/Fog; stage looks, ambient occlusion, shadow lift, baked maps | `pd_atmosphere.h`, `pd_lighting.h`; `docs/research/lighting.md` |
| Mechanics probes (#37) | **parked parts for future weapons**: launch a player, zones, status effects, size, chain hits, smoke, sounds, door seals, radar decoys, homing | only in the bank (`mechanics-probes/`, last in place at 129e86c); `docs/research/mechanics-probes.md` |

**Recipe for a new custom weapon:** pick the base for how it *behaves* and the look for its skeleton (the base's flags come along: clear 0x8 one-handed and 0x1000 pairs for a two-handed gun) -> row in `kList` -> own function copies -> rules blob + `pd_weapon_settings.h` rows + `packaging/mod_settings.toml` if the release differs -> effects -> model (`make_<name>.py`, `packaging/modpack.txt` lines) -> simulants (`BotAs...`/`BotNever` in the registry) -> hands-on scenario. Gemini and the Shredder are the most complete recent examples.

## 9. Traps that cost us time

**Weapons and effects**
- Bullets hit the *visible* geometry; the `cd_*` collision functions miss high walls and ceilings. For ricochets use `portal_find_rooms` + `bg_test_hit_in_room`, with at most 7 valid rooms in the list.
- The game's own hit test only sees on-screen players. Off screen, do your own line test + `chr_damage_by_laser`.
- Combat boost slows the clock for everyone in the match. Don't use it as a "haste" effect.
- Timers of a slowed or boosted player must use the unscaled frame time (`pd::phantom::g_dt60`).
- Scratch memory below the game's stack is only safe for a short call. `explosion_create` reads its room list again at its very end, when the deeper calls have written over it: that is how a replaced Drone crashes the other PCs.
- Damage dealt as weapon 31 (N-Bomb) disarms the victim. Use the custom weapon's own number.
- A tint is laid over the model (colour + amount), not multiplied. A green beam texture can't be tinted blue: put the colour in the texture.
- An explosion needs a room; it is drawn in the prop's *first* room. Re-register a moving prop's rooms exactly. Six explosions at once, at most.
- A stuck mine's parent is the door or object it is on. Freed object slots are reused: check flags before trusting an address.
- Clear caches of loaded models when a stage loads (`lv_init`): models of the last match are freed memory. Leaving a match also leaves stale simulant pointers (`IsLiveChr`).

**Models and textures**
- Matches draw the remastered mesh linked from the N64 file (u16 at the node's +2), and use the *lo* first-person file.
- The game's triangles are clockwise and its v runs upwards; glTF and Blender differ in both.
- Texture alpha is a cut-out, not a blend. Fill empty texture space with nearby colour, or small mips darken the seams.
- New parts painted from a tiny patch turn black (tiny mip): one constant UV per part.
- A slot's new texture needs the donor's N64 size in its record, or UVs tile. One smaller than the old picture still needs the old one's room.
- A gun's flash textures must be in its model file's texture list, or they never load.
- A borrowed model number must be in neither the third-person table nor the pickup table.

**Maps**
- `dev`'s map tools lack three fixes that are only on `tower`: rooms for glass floor pads, "light-pad" rooms (without them a map where every room sees every other can crash, lr 820D179C / 820D8644, mostly on clients), and `Map.tex_wrap`. Bring them over before making another open map.
- Glass: the game's line tests miss panes (`src/pd_glass.h` says how). Use `GlassBetween` in `src/main.cpp`, or `PdDartWall` with `glass`. A broken pane keeps its object and its shape for 20 s and only loses prop+1 bit 4. Whether glass stops a weapon's arcs and pulls is a setting of the weapon (`pd_dart_glass`, `pd_psg_glass`, `pd_fence_glass`, `pd_hydra_glass`).
- A room holds at most 5461 vertices (64 KB), or it draws garbage. A map with glass needs at least one portal.
- One-way waypoint links must be written at both ends with their flags, or simulants crash the game.
- Spawn degrees and the test pipe's angle differ: facing north, +x is on your left.
- Export a baked map without `python -I` (it hides numpy). Run the face and outfit tools without `-I` too.

**Settings, git, Windows**
- A saved setting keeps its old value. When a *default* changes, rename the setting.
- Two equal keys in a toml make the SDK drop the whole file and rewrite it almost empty.
- Player health is `player+228`; simulants use the character's own damage field.
- Submodules always show as modified (patches are applied to them): never commit them. After changing the SDK, regenerate `patches/rexglue.patch`.
- `git add` exact paths. Leave out untracked files you didn't make.
- PowerShell 5.1's `-Encoding utf8` adds a BOM: write commit messages with the Write tool to a new file, then `git commit -F`.
- Bash eats the backslashes in `-Clients F:\...`: quote them, or launch from PowerShell.
- `*.obj` is ignored repo-wide: a mockup needs `git add -f`.

## 10. Ideas and to-dos, none started

**`TODO.md`, at the top of the repository, is the list of everything open. Keep that one up to date.** What follows is only background.

- **Weapons:** Push Gun (knockback measured, see custom-weapons.md; the open question is which arenas have deadly drops). More weapons built from the parked mechanics. Simulants detonating their Detonator bolts.
- **Look:** glow on a gun's coloured parts, through N64 display lists as the muzzle flash does. A real muzzle light in the renderer. A strafe animation for simulants.
- **Bugs known and left:** what free play found, and how each was fixed, is in `docs/research/free-play-findings.md`. A Resolution other than 1280x720 crops the picture (upstream bug, wants its own branch). Crates of weapons without ammo are drawn but can't be taken. Simulants stall at Spires' east roof ladder. After losing track, a simulant picks the same target again. A joined PC's Weapons menu shows its own slots, not the host's.
- **Simulants can get through an Arclight MKII beam** (seen once): cause and what to try in `docs/plans/thunder-fence.md`.
- **Never tested:** `TODO.md`, section 3. The user wants to do those tests later.
- **Mods platform** (splitting the code into `core` + one folder per mod): studied, parked by the user. Conclusion: do it in the source tree, not as DLL plugins. The study is an untracked file on the main PC.

## 11. Where to look

| Question | Place |
|---|---|
| What does this address do? | `grep` in `docs/research/re-findings.md`, then `perfect_dark_config.toml`, then `tools/re` |
| How did we build X, and why this way? | `docs/plans/<x>.md` (outcome at the end), `git log --grep`, the PR text |
| How does the original game do X? | the N64 decomp; offsets often carry over, but verify each one (the player struct is shifted by 8 from about +0xD0) |
| Which hook runs at X? | `perfect_dark_config.toml`, each with a comment |
| How do I drive a menu in a script? | `tools/test-scripts/README.md`, "Recording a new menu path" |
| Decisions made for a mod | its plan in `docs/plans/`; until 2026-12-26 also a section in `CLAUDE.md` (`git show ddc9d6c:CLAUDE.md`) |
