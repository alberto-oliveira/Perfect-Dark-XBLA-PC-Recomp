# Friends release

How to share the modded game with friends: a private ZIP of the portable release, with the mods,
the custom gun models, the custom maps and the mod settings built in.

## Why it is private

- This fork is **public** on GitHub, so the ZIP is never published there (no GitHub release).
  You send it yourself (Discord, Google Drive, a USB stick...).
- The custom gun models (the mod pack, from `game\DataFiles\override`) are made from the game's
  own models and textures, so they are derived game data. The ZIP holds no original game files:
  `Make-Release.ps1` refuses any file identical to one from the game. Every friend still needs
  their own copy of Perfect Dark XBLA (the Xbox 360 package, Title ID 584109C2).

## Making a new build

A command-by-command checklist of these steps, written for an assistant to follow, is in
[friends-release-runbook.md](friends-release-runbook.md).

1. Bump `VERSION` (`0.9.1-mods.2` -> `0.9.1-mods.3`). The version shows in the launcher and in
   the game's Settings, so everyone can check they run the same build. Netplay doesn't compare
   versions; it only compares the override files, and only to write a warning in the log.
2. If a custom gun model changed, run its `tools\models\make_*.py --install` again so
   `game\DataFiles\override` is up to date. If a custom map changed, export it again with
   `tools\maps\export.py` into `game\DataFiles\custom_maps\<name>` (tools/maps/README.md).
   A new weapon or map also needs its lines in `packaging\modpack.txt`: only what that list
   names is shipped, so files of weapons still in development (like the Remote Turret's) and
   test maps (like the Sniper Range) stay out.
3. Run `tools\Make Friends Release.bat`. It builds the game, then runs `tools\Make-Release.ps1`,
   which:
   - builds the launcher (`packaging\Build-Launcher.ps1`; LLVM in `C:\Program Files\LLVM` or
     `F:\Workspace\LLVM`)
   - stages the game, the Visual C++ runtime DLLs and the mod pack (`packaging\modpack.txt`:
     gun files, faces, outfits and the saved squad into `resources\modpack`, each map into `resources\modpack\custom_maps\<name>`)
   - audits the folder: no game files, no logs, saves or scripts, no personal paths
   - writes `out\release\Perfect-Dark-Mods-v<VERSION>.zip`

   Then it copies the ZIP to `F:\share` (`-ShareDir` picks another folder; `-ShareDir ''`
   skips it). `F:\share` also keeps the installed copies used to test a release, one folder
   per version (`F:\share\Perfect-Dark-mods-v<VERSION>\Perfect Dark`).
4. Send the ZIP and tell your friends to read `README.txt`. Its section "THIS IS A MODDED
   BUILD" explains everything.

## What is different from the upstream release

| Part | Where | What |
|---|---|---|
| Updates off | `src/pd_update.h` (`kUpdatesEnabled`) | Check for Updates only says updates are off, and the launcher's `--update` refuses. The upstream updater would replace the mods with the original port. |
| Mod pack folder | `src/main.cpp` (`PdFileOverrideStartup`) | In the release layout the game reads the override files from `resources\modpack` and the custom maps from `resources\modpack\custom_maps`. Each import replaces `resources\assets` as a whole, so they can't live in there. A dev build still uses `assets\DataFiles\override` and `assets\DataFiles\custom_maps`. |
| Included squad | `src/pd_sim_roster.h` (`MergePack`), called from `PdFileOverrideStartup` | `resources\modpack\simulants.toml` holds saved simulants and squads. At each start the game adds those whose names the player's own `resources\userdata\simulants.toml` lacks; what the player saved is never changed. It isn't shipped in `userdata` itself: that would overwrite the player's file, and make the launcher think a fresh folder already has saves. |
| Default settings | `packaging/perfect_dark.toml` | Built into the launcher and written on first start: `pd_file_override = true`, `pd_n64_poison = true`, and the weapon settings that differ from their defaults. On its first start the game adds the full custom-weapons block. |
| Mod options | `packaging/launcher/` (`Mods`, `CurrentMods`/`ApplyMods` in `core.cpp`, the MODS page in `setup_window.cpp`) | The setup window's EXTRAS / MODS switch. The MODS page has six checkboxes: `net_private_match`, `pd_file_override`, `pd_n64_poison`, `pd_mp_weapon_shuffle`, `pd_solo_in_random`, and `pd_legal_screen_ticks` (0 or 180). Its last row is the host weapon tuning pill: Yours or Defaults, or Custom when the values were edited by hand. It starts from the toml, or from the built-in default on a first setup. Only the rows the player changes are written, when they press Play. To add an option, add a `Mods` field, a `kModKeys` row and a `kModDefs` row; the page has room for 6 checkboxes. |
| ZIP name | `tools/Make-Release.ps1` | `Perfect-Dark-Mods-v<VERSION>.zip`, so it can't be mistaken for an upstream release. |
| README | `packaging/README.txt` | Explains the modded build, updating by extracting the ZIP again, and reporting problems to you instead of the original project. |

## Updating your friends

There is no updater, so you send a new ZIP. Friends extract it over their old folder and let
it replace the files. `resources\assets` (the imported game data) and `resources\userdata`
(saves and settings) are kept, and no new import is needed.

A friend's `perfect_dark.toml` is written only on the first start, so changes to the default
settings in a later build don't reach existing installs. Most custom-weapon settings are
`[host]` ones, so when you host, your values apply anyway. For a client-side setting, tell
your friends what to change in `resources\userdata\perfect_dark.toml`.

If a later mod pack drops a file, the old file stays in a friend's `resources\modpack` after
extracting over the old folder. In that case tell them to delete `resources\modpack` before
extracting. `0.9.1-mods.3` is such a build: `mods.2` also shipped the Remote Turret's files.

Online, every PC needs the same custom maps (they take stage slots in folder order). When you
host from your dev build, its test maps (the Sniper Range in `custom_maps\zz_range`) are in
the Arena list too: don't pick them with friends, who don't have them.

## Playing online

The README's MULTIPLAYER section covers it: a virtual LAN such as Radmin VPN, ZeroTier or
Tailscale, then LAN or Direct Connect. Online play has to be switched on first: the game shows
a banner saying how (`net_private_match`).

### When only one friend can join

Joined players also talk to each other directly, always on UDP port 1000. If another program holds
that port on one friend's PC, that friend can still join the host alone, but whoever comes second
gets "failed to join". On 2026-12-27 the cause was old copies of the game, closed but still running.

- **Fix:** close the game, end every `Perfect Dark.exe` in Task Manager (or restart Windows), and
  join again.
- **Check, with the game closed** (it must print nothing):
  `Get-NetUDPEndpoint -LocalPort 1000,1001 -ErrorAction SilentlyContinue`
- **In that PC's log:** `bind to port 1000 failed` or `could not bind port 1000 again`.
- **In the other joined PC's log:** packets from that PC come from a port other than 1000
  (`recvfrom on port 1000 <- <address>:53801`).
