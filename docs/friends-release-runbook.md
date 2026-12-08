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
`game\DataFiles\override`) and `map <name>` lines (folders in `game\DataFiles\custom_maps`).

```powershell
$last = Get-ChildItem out\release\*.zip | Sort-Object LastWriteTime | Select-Object -Last 1
Get-ChildItem game\DataFiles\override, game\DataFiles\custom_maps -Recurse -File |
    Where-Object LastWriteTime -gt $last.LastWriteTime | Select-Object FullName
git diff --stat "$(git log -1 --format=%H --grep='friends-release' origin/dev)" origin/dev -- tools/models tools/maps packaging
```

- No files listed and no diff: nothing to do, go to step 4.
- Ask the user whether a new weapon model or a new map must ship. If yes, its lines go in
  `packaging\modpack.txt` (follow the existing blocks: one comment line naming the weapon or
  map, then its files). Don't add `zz_range` or the Remote Turret files (027B-027E,
  tex_0D05/0D06): they are left out on purpose.
- Don't rerun `make_carom.py`: the installed Carom files come from a Blender build and must
  be kept as they are.

## 4. Check that no game copy is running

```powershell
Get-Process | Where-Object { $_.ProcessName -like '*perfect*' } | Select-Object ProcessName, Id, Path
```

It must print nothing. If it prints anything, **STOP** and ask the user to close those copies.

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
- `Mod pack: 46 gun model files and 2 custom maps (atrium, spires)`: the counts change only
  if step 3 changed `modpack.txt`
- `Audit:` with `no forbidden items`, `none identical` and `no personal data`
- `Copied to F:\share\Perfect-Dark-Mods-v<VERSION>.zip`

Compiler warnings earlier in the log are normal. Anything else (an error, a failed audit, a
missing file) means **STOP**: report the last 40 lines of the log.

## 6. Make the test install

Copy the previous release's test install and extract the new ZIP over it, the same way a
friend updates. `<OLD>` is the previous version, `<NEW>` the new one.

```powershell
$old = 'F:\share\Perfect-Dark-mods-v<OLD>'
$new = 'F:\share\Perfect-Dark-mods-v<NEW>'
if (Test-Path $new) { throw "$new already exists" }
Copy-Item -LiteralPath $old -Destination $new -Recurse
Expand-Archive -LiteralPath "F:\share\Perfect-Dark-Mods-v<NEW>.zip" -DestinationPath $new -Force
(Get-ChildItem "$new\Perfect Dark\resources\modpack" -Recurse -File).Count
Select-String -Path "$new\Perfect Dark\resources\userdata\perfect_dark.toml" -Pattern '^pd_file_override'
```

- The file count is the gun files plus 5 per map (46 + 2 x 5 = 56 today).
- `pd_file_override = true` must be printed.

If `modpack.txt` dropped a file since the previous release, delete
`$new\Perfect Dark\resources\modpack` before `Expand-Archive`, and remember to tell the user
(their friends must do the same).

## 7. Commit and push

Commit only `VERSION` and, if changed, `packaging\modpack.txt`:

```powershell
git add VERSION packaging/modpack.txt
git commit -m "Friends release <NEW>" -m "Co-Authored-By: <your model attribution line>"
git push -u origin friends-release-N
```

## 8. Hand over to the user

Tell the user:
- the ZIP path (`F:\share\Perfect-Dark-Mods-v<NEW>.zip`), its size and SHA256 (from the log)
- the test install: `F:\share\Perfect-Dark-mods-v<NEW>\Perfect Dark\Perfect Dark.exe`
- the test to run: start it, check that Settings shows the new version, then host from the
  dev build and join from the test install (2 players). Close the test install when done:
  its exe is `Perfect Dark.exe`, so `Stop-Process -Name perfect_dark` doesn't close it, and
  a stray copy blocks the dev host's ports 1000/1001.
- anything friends must do by hand (delete `resources\modpack` before extracting; client-side
  toml changes)

## 9. After the user's test passes

Open the PR to `dev` (never to `main`, never upstream):

```powershell
gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev --title "Friends release <NEW>" --body "<what is in it, what the test checked>"
```

The user reviews and merges it.
