# Test scripts

Scripted netplay tests. Each game copy on this PC follows a script, so the copies
get from the boot screens into a match with no one at the controls.

```
"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario basic
"tools\Run Test Copies.bat" -Copies 3 -MuteAll -Scenario basic        (no build)
```

`Run-TestCopies.ps1 -Scenario <name>` writes each copy's script to `test_cmd.txt`
beside its exe and starts it with the test pipe on (`--pd_test_pipe`). The game
reads the file, deletes it, and runs it line by line
(`src/perfect_dark_app.h`, `TickTestPipe`).

## How a script is put together

| Copy | Script |
|---|---|
| host (copy 0) | `lobby-host.txt`, then `<scenario>/host.txt` |
| client N | `lobby-client.txt`, then `<scenario>/clientN.txt` or `<scenario>/client.txt` |

The lobby parts take every copy from boot to the lobby. The host's part also sets the arena to Felicity
through Game Settings > Advanced Setup > Arena, whatever its saved Game Setup says. The host's part ends
hosting; each client's part ends in the host's lobby. A scenario starts from
there.

Placeholders, filled in by Run-TestCopies:

| Placeholder | Becomes |
|---|---|
| `{players}` | the number of copies |
| `{clients}` | the number of copies minus 1 |
| `{copy}` | this copy's number (0 = host) |

## Commands

Blank lines are skipped, and `#` starts a comment, either on its own line or after a command.

**Input** (pad 0, works without window focus):

| Command | |
|---|---|
| `btn <a\|b\|x\|y\|start\|back\|up\|down\|left\|right\|lb\|rb\|ls\|rs> [ms]` | press a button (ls / rs = a stick press); several at once: `a+x` |
| `stick <lx> <ly> <ms>` / `rstick <x> <y> <ms>` | hold a stick (raw values, -32768..32767) |
| `trig <left> <right> <ms>` | hold the triggers (0..255) |
| `wait <ms>` | pause the script |

**Menus.** `<key>` is a menu item's address or its text id (below 0x10000). The menu trace prints both.

| Command | |
|---|---|
| `pressuntil <a\|b\|start> <def> [sec]` | press that button every 0.7 s until that menu is on top, e.g. `pressuntil b 825FA134`: past Game Over, back to the lobby |
| `leavematch [sec]` | Pause Menu > Exit Game > Yes, until Game Over or the lobby; starts over when a death closes the menu |
| `waitmenu <def\|title id\|none> [sec]` | wait until that menu is on top (`none` = no menu, e.g. the match started) |
| `pick <key> [sec]` | put the highlight on that row of the top menu, then press A |
| `pickrow <n> [sec]` | the same for the n-th row the highlight can sit on (0 = first); for rows whose text comes from a function |
| `choose <key> <index> [sec]` | open that dropdown, take option `index`: its position as shown, 0 = top (F3 on the open dropdown prints it) |
| `choosestage <key> <stage> [sec]` | `choose` on the Arena list (`825DDF58`), the entry of stage `stage` (`0x3A` or `58`): a game arena, a listed solo stage or a custom map. Fails at once if the stage isn't listed. Use it rather than row numbers, which move when the list changes |

**Network and other copies:**

| Command | |
|---|---|
| `waitnet <hosting\|joined> [sec]` | wait until this copy hosts, or has joined, a match |
| `waitplayers <n> [sec]` | host: wait until the lobby has n players (the host counts) |
| `signal <name>` | tell the other copies (an empty file in `out/test-sync`) |
| `waitsignal <name> [count] [sec]` | wait until `count` signals (default 1) start with `name` |

**Checking:**

| Command | |
|---|---|
| `waitstage <n> [sec]` | wait for a stage number |
| `log <text>` | a `[test]` line in the log |
| `shot <name>` | a screenshot to `<copy>/screenshots/<name>.png` |
| `peek <addr> <bytes> <tag>` / `poke <addr> <value>` / `pokeb <addr> <value>` | read / write guest memory (hex; `poke` a u32, `pokeb` a byte) |
| `cvar <name> <value>` | change a setting for this run |
| `arenamods <open\|up\|down\|left\|right\|confirm\|back\|reset> [count]` | open the Arena Modifiers panel (F9), or press one of its keys `count` times. It saves the toml when it closes after a change: reset `pd_atmo_*` after such a run (`pd_atmo_fog_amount` to 60) |
| `modmenu <open\|up\|down\|left\|right\|next\|prev\|confirm\|back\|reset\|resetsection> [count]` | open the mod menu (F8 panel), or press one of its keys `count` times. Its changes are saved to the toml when it closes: back the tomls up around such a run |

**The local player, in a match** (`src/pd_player.h`; each command waits until the
game has carried it out, at most 10 s). A `<player>` is a gamertag (`Zqhost`,
`Zqclient`, `Zqclient2`) or a number. Numbers are this copy's own and follow the
join order (the local player is always 0), so scripts are safer with names.

| Command | |
|---|---|
| `give <weapon>` | give a weapon (number, e.g. `29` or `0x1D`) and fill every ammo type |
| `equip <weapon>` | switch to a weapon the player has |
| `look <theta> <verta>` | set the view angles (degrees; verta up from the horizon) |
| `mouse <dx> <dy>` | move the mouse by that many counts (right, down), through the port's mouse look (sensitivity, aim sensitivity, zoom matching); logs theta/verta before the move, aiming, fovy and the aim factor (`mouse 0 0`: log only) |
| `face <player> [verta] [turn]` | aim at that player's chest (or in its direction, at that vertical angle), then turn `turn` degrees (its sign picks the side) |
| `aimat <player> <dy>` | turn to a player's eyes, `dy` units above or below them (0 head, -40 chest, -65 pelvis) |
| `tp <x> <y> <z> [theta]` | move there (onto the floor below that point), facing theta |
| `tp near <player> <distance>` | move to `distance` units in front of that player, facing them |
| `tp crate <n>` / `tp pickup <n>` | move onto ammo crate or weapon pickup `n`, as `crates` numbers them |
| `crates [tag]` | log every ammo crate and weapon pickup (there or taken, the crate's filled slots and custom ammo), and the custom ammo each simulant carries |
| `ammo <type> <rounds>` | set the local player's spare rounds of an ammo type (`0x1A`: docs/handoff.md section 7) |
| `team <player> <0-7>` / `team off` | from now on it is a team game and that player (or `bot0`..) is in that team; every copy has to say it, for every player (`argos-team` is an example). It writes to the game directly: the lobby's own Teams menus aren't used |
| `pos [tag]` | log every player's position, room, view, weapon, knockback speed, health (1 = full) and shield (8 = full; both right only for the PC's own player) |
| `bots [tag]` | log every simulant: position, weapon and function, clip, damage taken, blur, cloak |
| `simdump [tag]` | log the slot mask, the simulant Edit Simulant is editing, and every player and simulant config: name, head, body (and a simulant's personality and difficulty); works in the menus and in a match |
| `simname <slot> [name...]` | a simulant's name, as Edit Simulant > Name stores it when the typing box closes (no name = the game's own again) |
| `facepick` | as P in a Character dialog: picks the head on show (a game head, or a photo face's donor) as the next face's donor (`face_pick.txt` in the override folder, for `make_face.py keep`) |
| `simlook <slot>` | a random body and head for that simulant, as Edit Simulant > Randomize Look |
| `simprofile <slot> <row> <option>` | a row of Edit Simulant > Behaviours: `<row>` is its name in lower case without spaces (`retaliate`, `sidestep`, `retreat`, `losetrack`, `weaponsbyrange`, `targeting`, `speedtrait`, `weapons`, `nerve`, `aim`, `reaction`, `speed`, `favourite`), `<option>` its index as listed (0 = Off; a trait: 0 = As Personality, then the group's list; the percentages: 0 = 50% .. 5 = 100% .. 15 = 200%); `simprofile <slot> random` = Randomize |
| `roster <save <slot>\|add <name>\|remove <slot>\|squadsave <name>\|squad <name>\|list\|clear>` | the roster (`pd_sims_roster`, beside the exe): save a simulant (Edit Simulant > Save to Roster), add a saved one or a squad (Add Saved Simulant... / Add Squad...), remove a simulant, save every simulant as a squad (Save Squad), log the file, delete the file. `add`, `remove` and `squad` call the game, so they run while the Simulants dialog is open (follow them with a `wait`) |
| `track <frames>` / `track off` | log the local player like `pos` every N level frames |
| `waitpos <x\|y\|z> <'>'\|'<'> <value> [sec]` | wait until the local player's position passes a value (`waitpos y > 2100 40`: up a lift) |
| `until <x\|y\|z> <'>'\|'<'> <value> <times>` ... `end` | repeat the lines up to `end`, at most `times` rounds, until the local player's position passes the value (checked before each round; e.g. step at a lift's doors until inside) |
| `lifts [tag]` | log every lift (cabs and platforms): where it is (y = its floor, give or take 15) |
| `waitlift <x> <z> <'>'\|'<'> <y> [sec]` | wait until the lift nearest (x, z) is above / below height y (e.g. a platform at its bottom stop) |
| `watch <start> <end>` / `unwatch` | log the guest writes inside that address range (hex, end excluded) and the game function that made each (`sub_X+0x..`, at most 60 lines); `unwatch` stops and lists the writers with their counts |
| `watchplayer <offset> <bytes>` | `watch` on the local player's struct (page-wide: noisy) |

Weapon numbers (N64 order): 1 Unarmed, 2 Falcon 2, 6 Mauler, 14 Laptop Gun, 19 Shotgun,
20 Reaper, 24 Rocket Launcher, 25 Slayer, 27 Crossbow, 28 Tranquilizer, 29 Laser,
30 Grenade, 31 N-Bomb, 35 Combat Boost, 0x51 Demolition Bow (Detonator Crossbow), 0x52 Shredder, 0x44 Chronos, 0x4F Chameleon, 0x50 Swap Mine, 0x4D Hydra.

**The autopilot** (`src/pd_autopilot.h`; it plays this copy's player, see "Free play" below):

| Command | |
|---|---|
| `auto on` / `auto off` | start / stop playing |
| `auto goal <roam\|hold\|goto x y z\|hunt name>` | walk about and look for enemies (the default), stand still, go to a place, or follow one player (gamertag; `#8` and up for simulants) |
| `auto loadout <weapon> ...` | weapons it gets at every new life, one of them in hand |
| `auto skill <0-100>` | how fast it reacts and how well it aims (50) |
| `auto mischief <percent>` | how often it interrupts what it is doing with something odd (0) |
| `auto only <word>` | only moves with that word in their name, where a weapon has some (no word: all) |
| `auto seed <n>` | its random numbers |
| `auto status` | a log line: goals set and reached, times stuck, distance walked |
| `auto record` | write what this copy sees to `logs\freeplay-<process id>.jsonl` from now on (`src/pd_flight_recorder.h`) |
| `auto mark <start\|end\|done> <match> [text]` | a line in that file, for the analysis |

Every waiting command gives up after `[sec]` seconds (default 60). It then logs
`[test] FAILED <command> (stage, menu)` and drops the rest of the script, so a
stuck copy says where it stopped. Each finished command logs `[test] done: ...`.

## Recording a new menu path

Start the copies with `-TestPipe` (no scenario) and go through the menus by hand,
with the pad or keyboard. Each copy's log then has a `[test]` line for every stage,
every menu that opens (`def`, title id) and every row the highlight moves to (item
address, `#index`, text id). The row highlighted last before a menu changes is
the one that was pressed. Press F3 (with `pd_dev_hotkeys`) to log every row of the
current menu, and the selected option of an open dropdown.

## Free play

Unattended matches: three copies play by themselves, match after match, and a report says what looked
wrong (docs/plans/free-play.md).

```
python tools/freeplay/run.py --matches 10 --seconds 90
python tools/freeplay/run.py --matches 3 --arena 0x43 --weapons 0x48,0x4A --sims 8 --lag
python tools/freeplay/run.py --matches 10 --always 0x4D
python tools/freeplay/run.py --stress --seconds 300
```

- `--always` puts one weapon in everybody's hands in every match, beside the others: for a new weapon.
- `--regular 0x21,0x0E` picks the normal guns; together with `--always`, everybody also gets one of them.
- `--stress` plays one match for each weapon on Felicity with 8 simulants, where that weapon is the only one
  (about 100 minutes; `--weapons` picks some). Compare with its first match, the CMP150.
- `--stress --weapons 0x3E,0x3E,0x3E --chain 3` plays them without a restart in between; `--arena` and `--sims` work with `--stress` too.
- `--only eyes` keeps to the moves with that word in their name (`src/pd_autopilot_weapons.h`).
- `--copies 4` adds a third client, `F:\Workspace\pd-clients\pd-client-3` (127.0.0.7): with 8 simulants, the 12 characters a match can have.
  `Build-AndTest.ps1` doesn't copy to it: copy `perfect_dark.exe`, `rexgpu-xenos.dll` and `rexruntime.dll` by hand. Four copies need about 5.5 GB
  of free memory; on a PC with 16 GB keep such matches short.
- `run.py` plans the matches from a seed (arena, weapons, simulants, the way to end), plays them in
  chains without a restart in between, closes only the copies it started, and keeps everything in
  `out/freeplay/<date-time>/`: `summary.txt`, and for each chain `report.md`, the logs and the recordings.
- `make_session.py` turns a list of matches into the copies' scripts (the scenario `_session`, not in git).
- `analyze.py <folder>` compares the three recordings and writes `report.md`. A new kind of bug found by
  hand should become a new check there.
- How each weapon is used: `src/pd_autopilot_weapons.h`.
- To watch one match, or to play against two autopilots (three copies each):

```
"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario free-play -Vars stage=0x43 -ExtraArgs pd_file_override
"tools\Build and Test.bat" -Copies 3 -Mute -Scenario free-play-handson -Vars stage=0x43 -ExtraArgs pd_file_override
```

## Scenarios

- `auto-roam` (`-Vars stage=0x43`): the autopilot only walks, for about a minute; for work on finding the way.

- `basic`: start a match with the host's saved Game Setup, and take a screenshot on each copy.
- `host-settings`: as `basic`, then log every copy's handicap bytes (with the
  `[handicap]` and `[weapons]` lines, they show the host's settings reached
  everyone), and the host walks forward for 2 seconds.
- `handicap-slider` (2 copies): the online Handicaps dialog's stepped sliders. With no
  `pd_handicaps`, 3 taps right on the client's slider and 2 left on the host's must give
  175% and 80% (`[handicap] slider` lines, then bytes 0x8F and 0x70 on both PCs).
  `handicap-slider-handson`: the host stops in that dialog once the client is Ready.
- `mod-settings` (2 copies): the mod settings in `mod_settings.toml` beside the exe (pre-release
  fixes, step 1). No `cvar` lines: the host logs where its mod settings came from
  (`[settings]`) and its Shredder/Crossbow rules, then raises the Shredder's Bounces by 2 in the F8
  panel; read both files of the host's build folder afterwards (the new value must be in
  `mod_settings.toml`, no mod key left in `perfect_dark.toml`).
  A mod setting given with `-ExtraArgs` (`pd_xbow_damage=3`) wins over the file for that run
  only (`[settings] ... from the command line`), and is not written to the file at start.
- `xbow-blast` (2 copies): the Demolition Bow's own blast (pre-release fixes, step 3). The
  host lodges a bolt in the floor on Felicity and steps away; the client stands 300, 200 and then
  140 units from it (not closer: a player near a lodged bolt picks it up), and the host
  detonates. It read the removed `[xbowcal]` lines (TEMP_XBOWCAL), so it is kept in
  `tools/debug-bank/pre-release-fixes-scenarios/` with that code. The client's damage per round, with
  the defaults (120/230/1.5): none, +0.027, +0.176 (then a little more while the blast lasts);
  with `-ExtraArgs "pd_xbow_damage_radius=400,pd_xbow_damage=3"`: +0.195, then a kill.
- `detonator`: as `basic`, with the host's weapon slots 7-16 all Detonator
  Crossbows (`pd_mp_weapons`), for playing the Detonator Crossbow by hand.
- `gunmodel` (2 copies, start with `-ExtraArgs pd_file_override`): both players hold the
  Falcon 2; first-person screenshots (idle, firing, reloading, after a switch away and
  back) and each player's view of the other. With files in `game\DataFiles\override`
  (gun model research, `docs/research/gun-models.md`).
- `gunfar` (2 copies, `-ExtraArgs pd_file_override`): the client screenshots the host's
  third-person Falcon 2 from 250, 700 and 1500 units (texture mip levels).
- `shred-handson` (3 copies, `-ExtraArgs pd_file_override`, make_shredder.py's files
  installed): everyone gets the Shredder (0x52), the Falcon 2, the CMP150, the Shotgun and the
  SuperDragon, then play by hand. No Shields: in the lobby's own weapon set one lies where the host is
  put on Felicity (`tp -180 -700 165 0`), and the host wears it at once.
- `visuals-handson` (2 copies, `-ExtraArgs pd_file_override`, the files of make_slowgun.py,
  make_chameleon.py and make_phantom.py installed): the 2026-12 looks of Chronos, the Chameleon
  and the Phantom, with a Falcon, a Magnum, a Mauler and a Slayer to compare. No simulants; left in the match.
- `slow-handson` (2 copies, `-ExtraArgs pd_file_override`, make_slowgun.py's files
  installed): both players get Chronos (the Slow Gun, 0x44), the Reaper and a real DY357
  Magnum, with Chronos pickups in the extra slots, then play by hand.

- `cham-handson` (2 copies, `-ExtraArgs pd_file_override`, make_chameleon.py's files
  installed): both players get the Chameleon (0x4F), a silenced Falcon 2 and the Phoenix,
  with Chameleon pickups in the extra slots, then play by hand.
- `bots-handson` (2 copies + 3 simulants, `-ExtraArgs pd_file_override`): the game's
  weapon slots are the custom weapons, so the simulants fetch and use them; both players
  get all four, then play by hand.
- The lighting mod (docs/plans/lighting.md); its development scenarios (light-probe,
  -looks, -ao, -phantom, -gunfire) are in `tools/debug-bank/lighting-scenarios/`:
  - `light-handson` (2 copies, no simulants): `-Vars stage=<n>,looks=<0-1>,ao=<0-2>,lift=<0..0.55>`;
    the atmospheres Off, AO and Shadow Lift set on both copies; up to the match start, then
    play by hand.
  - `dark-handson` (2 copies, no simulants): `-Vars looks=<0-1>` (Classic / Enhanced); Felicity with the Falcon 2 and
    the CMP150, to compare guns, objects and players in dark places with the Stage Looks
  - `light-lift` (2 copies; Shadow Lift): `-Vars stage=<n>,time=<0-2>,x,y,z,th,verta`
    (Complex's spawn: `stage=0x1F,x=0,y=0,z=0,th=90,verta=-5`). The host shoots the view with
    `color_shadow_lift` Off / Light / Normal / Heavy (`lift-<stage>-t<time>-<level>`); under
    Night (`time=2`) the change must be about a quarter.
- The Swap Mine (0x50, `src/pd_swap.h`):
  - `swap-handson` (2 copies, `-ExtraArgs pd_file_override`, make_swapmine.py's files
    installed): no simulants; both players get Swap Mines and a Falcon 2, with Swap Mine
    pickups in every slot, then play by hand.
  - `swap-rules` (2 copies): the host sets every `pd_swap_*` setting away from its
    default; the client logs the host's values.
  - `swap-shoot` (2 copies): the client shoots the host's mine (gone on both PCs).
- The sniper (0x42, `src/pd_sniper.h`):
  - `snipe-handson` (both players get the sniper on the Sniper Range) is in
    `tools/debug-bank/sniper-scenarios/`: the Sniper Range was parked in
    `game/DataFiles/custom_maps_off/zz_range` on 2026-12-19 (the arena refresh).
  - `snipe-rules` (2 copies): the host sets every `pd_sniper_*` setting away from its
    default; the client logs the host's values.
  - The development scenarios (snipe-probe, -r1, -zoom, -glass, -punch, -thermal, -camo,
    -bots, -skin, -trails, -heat, -crouch) used the removed test switches; they are in
    `tools/debug-bank/sniper-scenarios/`.
- The Phantom (0x43, and the ghost's Wraith Hands 0x45, `src/pd_phantom.h`; docs/plans/phantom.md):
  - `phantom-handson` (2 copies, `-ExtraArgs pd_file_override`, make_phantom.py's files
    installed): no simulants; both players get the Phantom and a Falcon 2 on Felicity, with
    Phantom pickups in every slot, then play by hand.
  - `phantom-rules` (2 copies): the host sets every `pd_phantom_*` setting away from its
    default; the client logs the host's values.
  - The development scenarios (phantom-probe, -r1, -r2, -souls, -exorcise, -bots, -skin,
    -rocket, -doors, -step, -impact) used the removed test switches and TEMP logs; they are in
    `tools/debug-bank/phantom-scenarios/`. The Cuckoo's (the weapon the Phantom replaced) are
    in the history at b82488c.
- The Drone (0x46, `src/pd_drone.h`; docs/plans/drone.md):
  - `drone-replace` (3 copies, `-ExtraArgs pd_file_override -Vars stage=0x42`): client 2 deploys three Drones, each
    blowing up the one before; the other two must not crash. Read the `[drone]` lines ("launched here", "the old
    drone blows up") on all three; pictures dr-*.png on client 2.
  - `drone-handson` (2 copies): no simulants; both players get the Drone with 3 drones, a
    Falcon 2, a Rocket Launcher and the Chameleon, then play by hand. The development
    scenarios (`drone-look`, `-mode`, `-walls`, `-shoot`, `-edge`, ...; `give 0x46` gives one
    drone, Change Mode is `btn rb` then `trig`, or `trig` alone with none left) read the
    removed TEMP lines and are kept in `tools/debug-bank/drone-scenarios/`.
- Charge Dart Rifle (0x48, `src/pd_dart.h`; docs/plans/charge-dart.md), with 2 copies and
  `-ExtraArgs pd_file_override`, with make_dart.py's files installed:
  - `dart-handson`: no simulants; everyone gets the rifle, a SuperDragon, a Shredder and a
    Chameleon, and plays by hand (what to look at is at the top of its host.txt).
- The Warden ("Riposte" in the code; 0x49, `src/pd_riposte.h`; docs/plans/riposte.md), with 2 copies
  and `-ExtraArgs pd_file_override`, with make_riposte.py's files installed:
  - `riposte-handson`: no simulants; everyone gets it, a K7, a Charge Dart Rifle and a Shredder, and
    plays by hand (what to look at is at the top of its host.txt).
- The PSG (0x4A, `src/pd_psg.h`; docs/plans/psg.md), with 2 copies and `-ExtraArgs pd_file_override`,
  with make_psg.py's files installed:
  - `psg-handson`: 2 NormalSims; everyone gets it, and plays by hand (what to look at is at the top of
    its host.txt).
- The Arclight MKII ("Thunder Fence" in the code; 0x4B, `src/pd_fence.h`; docs/plans/thunder-fence.md),
  with 2 copies and `-ExtraArgs pd_file_override`, with make_fence.py's files installed:
  - `fence-handson`: 2 NormalSims; everyone gets it, and plays by hand (what to look at is at the top of
    its host.txt).
  - `fence-stop-handson`: no simulants, and a beam stops its owner too, to feel the blocking alone. (Don't
    open F8 in it: that would save the setting.)
- The Scorpion (0x4C, `src/pd_scorpion.h`; docs/plans/scorpion.md), with 3 copies and
  `-ExtraArgs pd_file_override`, with make_scorpion.py's files installed:
  - `scorp-handson`: 1 MeatSim, Felicity; everyone gets it, a Falcon 2 and a CMP150, and plays by hand
    (what to look at is at the top of its host.txt). `scorp-handson-villa` is the same in the open.
- `sims-leave` (3 copies): 2 NormalSims; the host ends a match in which some died, and everybody goes
  on past Game Over. Passes when every copy's log has "still runs after leaving". Run it after
  changing anything that goes through the characters every frame.
- The Pulsar DD-4E (0x4E, `src/pd_pulsar.h`; docs/plans/pulsar.md), with 3 copies and
  `-ExtraArgs pd_file_override`, with make_pulsar.py's files installed:
  - `pulsar-handson`: no simulants; everyone gets it, a Falcon 2 and a CMP150, and plays by hand (what to
    look at is at the top of its host.txt).
- The Hydra (0x4D, `src/pd_hydra.h`; docs/plans/hydra.md), with `-ExtraArgs pd_file_override` and
  make_hydra.py's files installed:
  - `hydra-handson` (3 copies): no simulants; everyone gets it, a Falcon 2 and a CMP150, the clients stand
    beside each other in front of the host, and you play by hand (what to look at is at the top of its host.txt).
- The Toxious N5 (0x39, `src/pd_gas.h`; docs/plans/gas.md), with `-ExtraArgs pd_file_override` and
  make_gas.py's files installed:
  - `gas-grid` (2 copies): pictures of Grid's floor and walls, then a mine, its cloud and its fire there.
  - `gas-handson` (3 copies): no simulants; everyone gets it, a Falcon 2 and a CMP150, the clients stand in
    front of the host, and you play by hand (what to look at is at the top of its host.txt).
- The Argos R1 (0x3A, `src/pd_argos.h`; docs/plans/argos.md), with `-ExtraArgs pd_file_override` and make_argos.py's
  files installed:
  - `argos-handson` (3 copies): no simulants; everyone gets it, a Falcon 2 and a CMP150; each client launches a
    spider at the start, then all play by hand (what to look at: in the script).
  - `argos-near` (2 copies): pictures of spiders launched from right in front of a wall, at the floor and at the ceiling.
  - The development scenarios are in `tools/debug-bank/argos-scenarios/`.
- The CI Rogue (0x3B, `src/pd_hijack.h`; docs/plans/hijack.md), with `-ExtraArgs pd_file_override` and
  make_hijack.py's files installed:
  - `hijack-base` (2 copies): shot, reload, change of function, crates; that a pickup brings no other weapon.
  - `hijack-rules` (2 copies): a mine turned, a faulty gun, Snatch, the launch. Read its pictures and `pos` lines.
  - `hijack-handson` (3 copies): no simulants; everyone gets it, a Falcon 2, a CMP150, a Laptop Gun and mines, the
    clients stand in front of the host, and you play by hand (what to look at is at the top of its host.txt).
- The Hunter (0x3E, "Beetle" in the code, `src/pd_beetle.h`; docs/plans/beetle.md), with `-ExtraArgs pd_file_override` and
  make_beetle.py's files installed:
  - `beetle-aim` (2 copies): the aim button with a beetle out and without one, held and as a switch (it
    writes the player's setting, and puts it back). Read its `mouse 0 0` lines.
  - `beetle-handson` (3 copies): no simulants; everyone gets it, a Falcon 2 and a CMP150, the clients stand in front of
    the host, and you play by hand (what to look at is at the top of its host.txt).
  - The development scenarios are in `tools/debug-bank/beetle-scenarios/`.
- The Plasma Rifle (0x3F, `src/pd_plasma.h`; docs/plans/plasma-rifle.md), with `-ExtraArgs pd_file_override` and
  make_plasma.py's files installed:
  - `plasma-glass` (2 copies, `-ExtraArgs pd_file_override`): the blast breaks a pane, fired by the host and then by
    client 1; the `-Vars` for Grid, Atrium and Felicity (whose windows never break) are in its `host.txt`.
  - `plasma-handson` (3 copies): no simulants; everyone gets it, a Falcon 2 and a CMP150. One client stands in front of
    the host and the other walks to and fro, and you play by hand (what to look at is at the top of its host.txt).
    `plasma-handson-villa` is the same in the open, for the sniper.
  - The development scenarios are in `tools/debug-bank/plasma-scenarios/`.
- The new looks of the Demolition Bow, Swap Mine, Drone and Longshot (docs/plans/last-looks.md), with
  `-ExtraArgs pd_file_override`:
  - `looks-handson` (2 copies): no simulants; everyone gets the four, a Falcon 2 and a CMP150, the client stands in
    front of the host, and you play by hand (what to look at is at the top of its host.txt).
- The custom weapons' light effects, all drawn by `ShredDrawQuads` (`src/main.cpp`), with `-ExtraArgs pd_file_override`:
  - `effects-handson` (3 copies): no simulants; the 16 weapons that use it, 8 with the host and 8 with each client,
    and a Falcon 2 and a CMP150. Play by hand (what to look at is at the top of its host.txt).
- A friends release (docs/friends-release-runbook.md, step 9), with `-Copies 1` and `-ExtraArgs pd_file_override`:
  - `release-handson`: the dev build hosts with the release's defaults, and the new release's test install joins by
    hand; you press Start, then play by hand (what to look at is at the top of its host.txt).
- Crates of custom ammo (docs/plans/custom-ammo-crates.md), with `-ExtraArgs pd_file_override`:
  - `crates` (2 copies, `-Vars shuffle=<true|false>`): each PC takes crates of the five weapons and an
    ordinary one; what each gives, that a full player leaves them, when they come back, and with the
    shuffle that they follow their pickup's new weapon. What to read is at the top of its host.txt.
  - `crates-sims` (2 copies + 2 NormalSims): the simulants take them (`[weapons] a crate of weapon` lines).
  - `spread-handson` (2 copies): the guns whose shots spread (`docs/plans/weapon-spread.md`), by hand.
  - `shared-ammo` (2 copies): the weapons that share their ammo (`src/pd_ammo.h`): the limits, one supply from gun to
    gun, and what a crate of each gives, on both PCs (`[test] spares` lines).
- Gemini (0x47, `src/pd_gemini.h`; docs/plans/gemini-rework.md):
  - `gemini-handson` (3 copies, `-ExtraArgs pd_file_override`, with make_gemini.py's files
    installed): no simulants; everyone gets Gemini, a Falcon 2, a CMP150 and a Rocket
    Launcher, then play by hand. The rules are in the host script's comments. The development
    scenarios (`gemini-rules`, `-echo`, `-bind`, `-immune`, `-look`, `-model`, `-ammo`,
    `-sims`, `-reload`) used the removed test switches and are kept in `tools/debug-bank/gemini-scenarios/`.
- Aim sensitivity (`src/pd_aim_sens.h`):
  - `aim-sens` (2 copies): each copy measures its own mouse turn (`mouse 100 0`) with
    `pd_aim_sensitivity 50`: not aiming (12° at sensitivity 1.5), aiming the Falcon 2 (6°),
    released (12°), aiming the Longshot at its three zooms (0.545° / 0.181° / 0.109°) and
    with `pd_aim_zoom_match false` (6°). Read the `[test] mouse` lines.
  - `aim-sens-handson` (2 copies, `-ExtraArgs pd_file_override`): both players get the
    Falcon 2, the Longshot and the Farsight, then play by hand.
- The Sniper Range (`tools/maps/maps/range.py`, parked in
  `game/DataFiles/custom_maps_off/zz_range`; move it back to `custom_maps` to play it): a
  30 m hall of two rooms with three glass panes across it.
- Remembered gun functions (`pd_keep_gun_function`):
  - `gunfunc` (2 copies): the host picks the Falcon 2's 2nd function, the client shoots
    it dead; after the respawn both PCs' copy of the host's choice must still be 2nd
    (peeks `02`). With `-ExtraArgs no-pd_keep_gun_function` it goes back to `00`.
  - `gunfunc-handson` (2 copies): both players get a Falcon 2, CMP150, Shotgun and Laser
    on Felicity, then play by hand.
- A simulant's full inventory (the guard in main.cpp `PdBotPickupNoSlot`):
  - `invfull-handson` (2 copies + 4 simulants): the game's 10 slots, then play by hand
    (`[sims] inventory full` lines in the host's log). The development scenario,
    `invfull`, used the removed test switches; it is in
    `tools/debug-bank/simulant-inventory-fix-scenarios/`.
- Ragdolls (`src/pd_ragdoll.h`):
  - `ragdoll-handson` (2 copies + a MeatSim and an EasySim, `-Vars stage=0x43`, `0x20` or `0x2C`): pistol,
    automatics, Shotgun, Grenade and Rocket Launcher in the slots and in both players' hands, then
    play by hand.
  - The rework's `ragdoll-looks` (staged deaths, filmed) and `ragdoll-auto` (autopilots fight, for the logs) used
    the removed verb `hurt` and the removed logs; they are in `tools/debug-bank/ragdoll-rework-scenarios/`.
  - The first ragdoll's development scenarios (`ragdoll-probe`, `-statue`, `-fall`, `-deaths`,
    `-walls`, `-stress`) used the removed test verbs `hurt` and `giveup`; they are in
    `tools/debug-bank/ragdoll-scenarios/`.
- 8 simulants online (`PdHookKeepEightSims`, perfect_dark_hooks.cpp):
  - `eight-sims` (2 copies, `pd_unlock_all_multiplayer` on both): the host adds 8
    simulants and starts; the client clears its save's "8 simulants" unlock byte. The
    slot masks must stay the same from the lobby to the match (`mask16` `....0FF1`,
    `mask32` `0000FF03`), the watch must log no write to the u16 mask, and `bots` must list
    8 simulants on both PCs.
  - `eight-sims-handson` (2 or 3 copies, `pd_unlock_all_multiplayer` on all): 8
    simulants (2 of each difficulty, Easy to Perfect) on the host's arena, then play by hand.
- Character customization (`src/pd_characters.h`, docs/plans/character-custom.md):
  - `chars-mix` (2 copies): the host adds a simulant and steps its head carousel (12
    heads) and body carousel (3 bodies); the client does the same for its own player
    through Player Setup > Character (that dialog opens on the body carousel). With
    `pd_mix_heads` on the heads step one by one through every group and a body change
    keeps the head; at the match start both PCs' `simdump match` lines must agree.
  - `sims-names` (2 copies): the host names two simulants (`simname`), changes one's
    difficulty (the game makes its names again: ours stay), clears a name (the game's
    comes back) and renames it; the client's `simdump lobby` and `simdump match` must
    show the host's names. Then random looks: `simlook`, the Randomize Look row, and a
    simulant added with `pd_sims_random_look` on (not its profile's body); the client's
    match dump must show the same heads and bodies.
  - `sims-switches`, `sims-tuning`, `sims-traits` read the mod's debug log lines, so they
    moved to `tools/debug-bank/character-custom-scenarios/` with that code at the cleanup.
  - `sims-roster` (2 copies, roster file `test-roster.toml`): simulant 0 ("Ripley", with
    traits, tuning, a favourite and a random look) is saved, removed and added back
    (its `simdump` lines must match), three simulants are saved as the squad "Aliens",
    removed and added back, then the Add Saved Simulant... list is opened and its first
    entry chosen (the list closes; a fourth simulant). The client's match dump shows
    the same names, heads and bodies.
  - `face-check` (2 copies, `-ExtraArgs pd_file_override`, at least one face installed:
    tools/faces/README.md): simulant 0 gets head 74 (face 0), the host takes the last
    face in its head carousel. Screenshots of both Character dialogs (the face drawn) and
    of the host as the client sees it; `simdump picked/closed/lobby/match` must keep the
    host's face head (leaving Player Setup used to reset it), and the client's match dump
    shows it.
  - `face-view` (1 copy, `-ExtraArgs pd_file_override`): opens Player Setup > Character on
    the head carousel at the first face (head 74; screenshot `face-view`), then leaves it
    to you: left / right go through the heads, P picks the one on show as a donor (tools/faces/README.md).
  - `face-pick` (1 copy, `-ExtraArgs pd_file_override`, 1+ face): `facepick` on face 0
    (`[faces] picked donor head <its donor>`), carousel head 73 (game head 151: `not in
    donors.json`) and carousel head 6 (game head 7). Leaves head 7 in `face_pick.txt`.
  - `face-model` (2 copies, `-ExtraArgs pd_file_override`): as `face-check`, plus the
    client's shots of the host from both sides (`face-model-side-a/b`), for a face whose
    head mesh was edited in Blender (the host wears the last face).
  - `outfit-check` (2 copies, `-ExtraArgs pd_file_override`, outfit 0 installed): the
    body carousel from body 0 to the left (the outfit, then 60: 61-63 skipped), the host and
    simulant 0 in outfit 0, the client's shots of the host (`outfit-*`), then the client
    shoots the host and looks again after the respawn (`outfit-respawned`).
  - `suits-check` (2 copies, `-ExtraArgs pd_file_override`, outfits 1-3 from
    `make_suits.py`, faces 3 and 4): the Character dialog on each suit with face 4
    (`suits-menu-*`), then in a match the host in outfit 1 with face 3: its first-person
    sleeve (`suits-fp-*`) and the client's shots of it (`suits-front/close/side-*`).
  - `outfit-leave` (2 copies, the client's override folder with outfit 0): the client wears
    outfit 0 in a Villa match, the host leaves, the client presses on past Game Over. Checks
    `[outfits] stage load: 1 outfit models dropped` before the menus' spawn, a fresh model
    for it, and no crash (the outfit model cached in the match used to be reused).
  - `outfit-handson` (2 copies, `-ExtraArgs pd_file_override`, outfit 0 installed): the host
    as ADM in outfit 0; starts the match (no simulants).
    Play by hand.
  - `charcust-handson` (2 copies, `-ExtraArgs pd_file_override`): 4 simulants with names,
    random looks, different traits and tuning, one wearing face 0; starts the match with
    the `[sims]` log on. Play by hand.

- Solo stages as arenas (`src/pd_stages.h`, docs/plans/arena-refresh.md). The Arena list's
  Solo Missions are Carrington Villa 0x2C, Chicago 0x1D, Area 51 Infiltration 0x2F and
  Carrington Institute 0x2D; each scenario takes the stage with `-Vars stage=<number>`:
  - `solo-pick` (2 copies): a match on the stage; the `[stages]` lines (setup built, the
    same fingerprint on the client, kept and left-out object types), screenshots of the
    four directions, and the client's rocket kills the host.
  - `solo-bots` (2 copies + 4 MeatSims): every simulant logged every 3 s for 75 s (`bots
    tNN`): they must move, change floors and pick up weapons.
  - `villa-doors` (2 copies): Villa without its doors: a shot north, west, south and east
    at each of the 16 former doorways (`villa-doorNN-<dir>`): the rooms past them drawn.
  - `villa-roof` (2 copies, no `-Vars`): Villa's three roof teleporters (`[maps] teleport:
    player to ...`, `pos tpN-arrived` in room 101 on the roof), then a walk off each roof
    edge: north (the fall catch puts the player on the north path), west (lands in the
    garden), the inner side (down into the courtyard), south (a wall).
  - `solo-handson` (2 copies): start a match on the stage, then play by hand.
- Fixes of the game's own glitches (`src/pd_game_fixes.h`):
  - `glitches-handson` (2 copies): Felicity, the host in front of the sliding door (pad 76),
    then play by hand: the door, running on flat floors and stairs, a real drop.
- Map atmospheres (`src/pd_atmosphere.h`, docs/research/stage-files.md "Atmosphere"):
  - `atmo` (2 copies): `-Vars stage=<n>,time=<0-3>,lights=<0-2>,fog=<0-2>,amount=<10-100>` plus two spots,
    `ox,oy,oz,oth` and `ix,iy,iz,ith` (tp coordinates and theta; `0,0,0` keeps the spawn).
    Both PCs log `[atmo] stage ...: <choice>` (the client's "host's choice") and shoot both
    spots; under Blackout the host fires a Falcon 2 shot. Villa's spots:
    `ix=-1820,iy=111,iz=1350,ith=0,ox=300,oy=120,oz=1700,oth=90`.
  - `arena-mods` (2 copies): the Arena Modifiers panel's keys set Night + Blackout + Fog 30% and
    Stage looks Enhanced in the lobby; the match on Villa starts with it on both PCs; "Randomise
    all" in a match saves 3/2/2 (the amount stays 30, the looks Enhanced); the client's change
    is refused. It leaves the host's toml on Random and the looks Enhanced: put them back.
  - `atmo-handson` (2 copies): `-Vars stage,time,lights,fog` as `atmo` (the fog amount is
    the toml's), then play by hand.
  - The development probes are in `tools/debug-bank/arena-refresh-scenarios/`.
- Custom maps (the Atrium is the Arena list's first custom map, stage 0x3A; scenarios find
  its row with `choosestage 825DDF58 0x3A`):
  - `atrium-handson` (2+ copies): start a match on the Atrium, then play by hand.
  - `custom-atrium` (2 copies): the Atrium walk-through: doors (automatic, plain, manual),
    a corridor, both stairs, the four ladders, both bridges, the glass drop, both
    teleporters, the speed strip, screenshots. `custom-atrium-bots` (+4 simulants): where
    the bots go, ladders, manual doors, bridges, nobody stuck.
  - `custom-quit` (+4 simulants, the host quits) and `custom-leave` (the client quits,
    both press on past Game Over): leaving a match must not crash either PC.
- Spires (the second custom map, stage 0x3E = 62):
  - `spires-handson` (2+ copies): start a match on Spires, then play by hand.
  - `custom-spires` (2 copies): the walk-through: every ramp and ladder, the bridges and
    drops, the glass bridges and the covered bridge's glass roof, the towers, the rooms
    and Area 52 doors, the elevator, the four platform lifts, the teleporters and jump
    pads, every spawn and weapon spot. `custom-spires-bots` (+4 simulants, the host on
    the West's roof): where the bots go; nobody should stand still for long.
  - The development scenarios (refinement steps, the elevator spike on Grid and on a
    test map, ladders, the ramp) are in `tools/debug-bank/spires-scenarios/`.

`face` and `tp near` also take a simulant, written `bot0` .. `bot7` (the host's order;
joined PCs list simulants in another order).

The Charge Dart Rifle's development scenarios (base, charge, stun, levels, coil, simulants, host
rules, model, strafing; `dart-third`, the light and beams on a rifle seen in another's hands, works
without) need its debug code back: they are in
`tools/debug-bank/charge-dart-scenarios/`.

The Warden's development scenarios (what the barrier stops, blasts, the lance, simulants shooting at
it and using it, fire rate, pictures, host rules) need its debug code back: they are in
`tools/debug-bank/riposte-scenarios/`.

The PSG's development scenarios (the orb, the pull and the burst, pictures, simulants, host rules) need
its debug code back: they are in `tools/debug-bank/psg-scenarios/`.

The Arclight MKII's (nodes, blocking, the overload, pictures, simulants, host rules, and `duo-check` with
the PSG) are in `tools/debug-bank/thunder-fence-scenarios/`.

The Scorpion's (firing and reload, the two salvos and whom they seek, the model, the look and sounds,
simulants, glass) are in `tools/debug-bank/scorpion-scenarios/`.

The Pulsar's (flight, bursts, the sensor, waiting orbs, pictures, simulants, host rules) need its debug
code back: they are in `tools/debug-bank/pulsar-scenarios/`.

The Hydra's (the charge, the chain with two and three targets, the mark and its shooter, a Warden's barrier,
pictures, the model, simulants, host rules) need its debug code back: they are in
`tools/debug-bank/hydra-scenarios/`.

The CI Rogue's (every kind of device, the Argos' spiders, the glitches, two thieves at one gun, the hovering gun, simulants,
teams, a thief who dies or leaves, a gun that changes as it is taken) need its debug code back: they are in `tools/debug-bank/hijack-scenarios/`.

The Toxious N5's (mines, clouds, hiding, poison, what lights the gas, the fire, the model, simulants, host rules)
need its debug code back: they are in `tools/debug-bank/gas-scenarios/`. The checks for the next weapons are in
`tools/debug-bank/weapon-probes-scenarios/`.

The development scenarios of the 2026-12 looks of Chronos, the Stalker and the Phantom (models, the
reload's capsule, the spirit, the charge light) used the removed test switches: they are in
`tools/debug-bank/weapon-visuals-scenarios/`.

The Shredder's development scenarios (shells and functions, reload, bounces, the split, look, moving parts, the gun on the floor,
flash, model, simulants) need its debug code back: they are in
`tools/debug-bank/shredder-scenarios/`, with the script that compares the PCs' paths. The Carom
LX's (the weapon it replaced) are in `tools/debug-bank/ricochet-laser-scenarios/`. So do
Chronos's (probe, fire rate, slow, poison, tint, model, temporal effects):
`tools/debug-bank/slow-gun-scenarios/`. The Chameleon's (fire rate, through walls, cloak seen by
bystanders, Sonar Pulse and host rules, model) are in `tools/debug-bank/chameleon-scenarios/`.
The weapon fixes' (Stream reach, Chronos haste/shield/deaths, damage on a Chameleon holder,
power/fire rate/clip tuning) are in `tools/debug-bank/weapon-fixes-scenarios/`. The
simulant and disarm ones (custom weapons for simulants, Chronos and the Carom on simulants,
the client crash stress test) are in `tools/debug-bank/custom-weapons-behaviour-scenarios/`. The Swap Mine's (the
tag gun it started as, the mine, teleports, simulants, model, ammo, mid-air, the safeguard,
pickups) are in `tools/debug-bank/swap-mine-scenarios/`.
The custom maps' development scenarios (hello room, Felicity copy, the toolkit's test map,
the manual door, and the removed pilot map with its scenarios) are in `tools/debug-bank/custom-maps-dev-scenarios/`, and the sky
investigation's in `tools/debug-bank/custom-maps-sky-scenarios/`.
