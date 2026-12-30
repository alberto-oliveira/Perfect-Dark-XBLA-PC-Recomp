# Friends release: step-by-step runbook

A checklist an assistant (any model) follows to make a new friends release. The background
and the reasons are in [friends-release.md](friends-release.md); this file only lists what to
run and what to check. Follow the steps in order and stop at any **STOP** line: report to the
user and don't guess.

Ground rules:
- Never publish the ZIP anywhere (no GitHub release, no upload). It is private.
- Never touch the upstream repository. PRs go to the fork's `dev` only.
- Never start or close the game yourself in this runbook. The in-game test is done by the user.
- Commands below are PowerShell, run from `F:\Workspace\git\pd`.

## 1. Check the starting point

```powershell
git fetch origin
git status -sb
Get-Content VERSION
gh pr list --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --state open
```

- `VERSION` must hold the new version, e.g. `0.9.1-mods.5`. The user bumps it. If it still
  holds the version of the last ZIP in `out\release\` (`Get-ChildItem out\release\*.zip`),
  **STOP** and ask which version to use.
- If open PRs are listed, ask the user whether those mods must be merged first. **STOP** until
  answered.
- Ignore submodule lines (`m rexglue-sdk`, `m thirdparty/...`) and untracked `examples/`,
  `models.json`: they are local and must not be committed.

## 2. Make the release branch from `dev`

`N` is the number after `mods.` in `VERSION`.

```powershell
git switch -c friends-release-N origin/dev
```

A modified `VERSION` is carried over to the new branch. If `git switch` refuses because of
local changes, **STOP** and report the message.

## 3. Check whether the mod pack changed

The mod pack is listed in `packaging\modpack.txt`: `gun <file>` lines (files in
`game\DataFiles\override`), `map <name>` lines (folders in `game\DataFiles\custom_maps`),
`face <slot>` lines (photo faces, with `faces.toml`) and `outfit <file>` lines (custom
outfits, with `outfits.toml`) and `roster simulants.toml` (saved simulants and squads).

The roster is the `simulants.toml` the game saved in the user's build folder, copied to
`game\DataFiles\override`. It names real people: it stays out of git, like the faces.

```powershell
$last = Get-ChildItem out\release\*.zip | Sort-Object LastWriteTime | Select-Object -Last 1
Get-ChildItem game\DataFiles\override, game\DataFiles\custom_maps -Recurse -File |
    Where-Object LastWriteTime -gt $last.LastWriteTime | Select-Object FullName
git diff --stat "$(git log -1 --format=%H --grep='friends-release' origin/dev)" origin/dev -- tools/models tools/maps packaging
```

- No files listed and no diff: nothing to do, go to step 4.
- Ask the user whether a new weapon model, map, face or outfit must ship. `faces.toml` is
  positional (face i = head 74 + i): every face slot it lists must ship, test faces included. If yes, its lines go in
  `packaging\modpack.txt` (follow the existing blocks: one comment line naming the weapon or
  map, then its files). Don't add `zz_range` or the Remote Turret files (027B-027E,
  tex_0D05/0D06): they are left out on purpose.
- The Carom LX's old files (0277-027A, tex_0D04) are no longer shipped (its tex_0D02 and tex_0D03 are the Scorpion's blue ones now): the Shredder
  replaced it.

## 4. Check that no game copy is running

```powershell
Get-Process | Where-Object { $_.ProcessName -like '*perfect*' } | Select-Object ProcessName, Id, Path
```

No copy may run from this checkout's `out\build`, from its clients (`pd-client`, `pd-client-2`) or
from `F:\share`: if one does, **STOP** and ask the user to close it. Copies of the other checkout
may stay open; if they are in a test, ask before building, as the build slows them down.

## 5. Build and package

The batch file ends with a "press any key" pause; redirecting its output makes it finish on
its own. The build takes a few minutes (allow up to 10).

```powershell
& "tools\Make Friends Release.bat" *> "$env:TEMP\friends-release.log"
"exit $LASTEXITCODE"
Get-Content "$env:TEMP\friends-release.log" -Tail 25
```

Check the end of the log:
- `exit 0`
- `ZIP:      ...\out\release\Perfect-Dark-Mods-v<VERSION>.zip` with the new version
- `Mod pack: 338 gun model files, 2 custom maps (atrium, spires), 4 photo faces, 38 outfit
  files and 1 saved roster` (mods.7): the counts change only if step 3 changed `modpack.txt`
- `Audit:` with `no forbidden items`, `none identical` and `no personal data`
- `Copied to F:\share\Perfect-Dark-Mods-v<VERSION>.zip`

Compiler warnings earlier in the log are normal. Anything else (an error, a failed audit, a
missing file) means **STOP**: report the last 40 lines of the log.

## 6. Make the test install

Copy the previous release's test install and extract the new ZIP over it, the same way a
friend updates. `<OLD>` is the previous version, `<NEW>` the new one. Check first that the
old install has `Perfect Dark\resources\assets` (an imported game) and that its
`resources\runtime\version.txt` names `<OLD>`. `$old` is the folder that holds
`Perfect Dark.exe` and `resources`: since
2026-12-27 it is `F:\share\Perfect-Dark-mods-v0.9.1-full\Perfect Dark`, which the user updates by
hand (leave it as it is, and copy from it).

```powershell
$old = '<the folder holding the old Perfect Dark.exe>'
$new = 'F:\share\Perfect-Dark-mods-v<NEW>'
if (Test-Path $new) { throw "$new already exists" }
New-Item -ItemType Directory $new | Out-Null
Copy-Item -LiteralPath $old -Destination "$new\Perfect Dark" -Recurse
Remove-Item -LiteralPath "$new\Perfect Dark\resources\modpack" -Recurse -Force
Expand-Archive -LiteralPath "F:\share\Perfect-Dark-Mods-v<NEW>.zip" -DestinationPath $new -Force
(Get-ChildItem "$new\Perfect Dark\resources\modpack" -Recurse -File).Count
Select-String -Path "$new\Perfect Dark\resources\userdata\perfect_dark.toml" -Pattern '^pd_file_override'
```

- The file count is the gun files, 5 per map, 4 per face plus `faces.toml`, and the outfit
  files plus `outfits.toml`, and the roster (mods.7: 338 + 10 + 17 + 39 + 1 = 405).
- The mod pack is deleted before extracting, as friends do: an old install can keep files a
  release no longer ships (the mods.4 install still had mods.2's Remote Turret files).
- `pd_file_override = true` must be printed.
- `resources\runtime\mod_settings.toml` must be there (since mods.5): the release's mod
  settings, which replace the friend's own on the first start.

Tell the user that friends should delete `resources\modpack` before extracting, above all when
`modpack.txt` dropped a file since the previous release.

## 7. The guide page for the friends

`F:\share\Perfect-Dark-Mods-v<NEW>.html`, in Portuguese: what each version brought, and a card for
every custom weapon with its picture. Copy the last version's page and change the copy (`guide-mods7.py` in
`F:\Workspace\pd-models\friends-guide\` made the mods.7 page from the mods.6 one). It is not in git and not in the ZIP.
Never mention the Toxious N5's hidden property (`docs/plans/gas.md`, "Poison").
- Take the numbers from the defaults in `src/main.cpp` and from `packaging\mod_settings.toml`, not
  from `docs/plans`: the plans keep the first values.
- The pictures are the Blender renders in `F:\Workspace\pd-models\<weapon>\...\view_three.png`,
  made smaller and embedded, so the page is one file.

## 8. Commit and push

Commit `VERSION` and whatever else the release changed (`packaging\modpack.txt`,
`packaging\README.txt`, `tools\Make-Release.ps1`, this runbook):

```powershell
git add VERSION packaging/modpack.txt
git commit -m "Friends release <NEW>" -m "Co-Authored-By: <your model attribution line>"
git push -u origin friends-release-N
```

## 9. Hand over to the user

Tell the user:
- the ZIP path (`F:\share\Perfect-Dark-Mods-v<NEW>.zip`), its size and SHA256 (from the log)
- the test install: `F:\share\Perfect-Dark-mods-v<NEW>\Perfect Dark\Perfect Dark.exe`
- the test to run: start it, check that Settings shows the new version, then host from the
  dev build and join from the test install (2 players). On the same PC the test install needs
  its own address: `net_address = "127.0.0.2"` in its `resources\userdata\perfect_dark.toml`
  (the dev host is `127.0.0.1`), set before both copies start (a host started while the other
  copy had no address can fail the join: restart the host), then Join Match > Direct Connect
  to `127.0.0.1`. Close the test install when done:
  its exe is `Perfect Dark.exe`, so `Stop-Process -Name perfect_dark` doesn't close it, and
  a stray copy blocks the dev host's ports 1000/1001.
- the host's command: `"tools\Run Test Copies.bat" -Copies 1 -Scenario release-handson -ExtraArgs pd_file_override`.
  The scenario opens the lobby and gives the host the release's defaults (update its `cvar` lines first)
- anything friends must do by hand (delete `resources\modpack` before extracting; client-side
  toml changes)

## 10. After the user's test passes

Open the PR to `dev` (never to `main`, never upstream):

```powershell
gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev --title "Friends release <NEW>" --body "<what is in it, what the test checked>"
```

The user reviews and merges it.
