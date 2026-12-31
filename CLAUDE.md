# Perfect Dark Modding

This file describes the workflow for perfect dark modding using Claude Code. Some instructions within this file may contradict the current project memory; since this file is more recent, update the memory to consider changes in workflow.

## Starting on a new machine, or with no memory

- Read `docs/handoff.md` first: state of the work, machine setup, map of the code, IDs in use, lessons. Addresses are in `docs/research/re-findings.md` (grep it, don't read it whole).
- If something in them turns out wrong or out of date, fix it in the same PR.

## General Instructions
- Every mod will start with a thorough planning.
- The initial planning stage should try to anticipate all in-game testing that will be carried-out by me; however, I understand that new tests may be needed as development proceeds.
- The initial planning stage should try to anticipate all debug functions and hooks that should be added; however, I understand that new debug functions and hooks may be needed as development proceeds.
- No unit testing.
- When possible, prefer to have utility functionality within header files; examples of this pattern are the `pd_update.h` and `pd_handicap.h` files.
- Development focus is on netplay, you can disregard local play.
- Break-down your work in smaller steps to be commitable.
- You can commit and push the work yourself, but if any new functionality requires in-game debugging, don't commit before I confirm to you the results.
- I will open a feature branch for each mod, from `dev`; when done developing the mod, you can open a PR to `dev` for my review.
- I intend to learn from your mod development, so make sure your code is as straightforward as possible and contains comments to explain complex parts.
- When requiring in-game testing, provide me:
    - The build command
    - If the test requires more than 1 player, and how many it does require
    - Instructions of how to carry out the test
    - A summary of what has been done so far: modified files, why they have been modified, and what has been modified

## Test pipeline

- Test rounds use `tools\Build and Test.bat` (configure/codegen only when needed, build, copy, start) and, where possible, a scripted scenario from `tools\test-scripts\` (see its README), so the copies reach the match by themselves.
- A test request names the command with its scenario, e.g. `"tools\Build and Test.bat" -Copies 3 -Mute -Scenario psg-handson`. A mod that needs its own setup or in-match actions gets its own scenario in `tools\test-scripts\<name>\`.
- Claude may run a scenario itself when the result can be read from logs and screenshots, but asks me each time before starting or closing the copies, unless I said otherwise for that mod. Anything that needs eyes or feel is still tested by me.
- New menu paths are recorded by starting the copies with `-TestPipe` and going through the menus by hand (the `[test]` lines in each log).

### Two sets of copies, in parallel

The main clone and the worktree each have a host and two clients, and both sets can run at the same time:

| | Main clone | Worktree |
|---|---|---|
| Host | `F:\Workspace\git\pd\out\build\win-amd64-release` | `F:\Workspace\git\pd-wt\out\build\win-amd64-release` |
| Clients (`F:\Workspace\pd-clients\`) | `pd-client`, `pd-client-2` | `pd-wt-client`, `pd-wt-client-2` |
| `net_address` (host, client 1, client 2) | 127.0.0.1, .2, .3 | 127.0.0.4, .5, .6 |
| `net_join_address` (clients) | 127.0.0.1 | 127.0.0.4 |
| Monitor | 1 | 2 |

- On its monitor, a set has the host in the middle of the top half, and the two clients side by side on the bottom half. The scripts pick the clients, the monitor and the places from the checkout they are started from: no `-Clients` or `-Monitors` needed.
- Before a run, Claude lists the `perfect_dark` processes (`Id`, `StartTime`, `Path`). Copies of the other checkout may stay open; if copies of the same checkout are running that Claude didn't start, it asks me first.
- Claude closes only the copies it started, by the process ids `Run-TestCopies.ps1` prints (`Stop-Process -Id <ids> -Force`), never by name.

### Automated tests

- Every window is muted: `-MuteAll`.

### Hands-on tests

- The host's window is not muted, the clients' are: `-Mute`.
- Simulants only when strictly necessary, and at most 2: one of Meat difficulty, the other Easy.
- The arena depends on what the test needs: closed spaces on Felicity (stage 0x43), verticality on G5 Building (0x20), open spaces on Villa (0x2C).
- On Felicity everyone starts in the main corridor, at the foot of the stairs. Automated tests use it too; the ducts are only for a test that strictly needs them. Host `tp -180 -700 165 0`, client 1 `tp -250 -700 450 180`, client 2 `tp -110 -700 450 180`.
- No Shields.
- Always include pistols and automatic weapons, to test how the mod behaves with them.
- When a custom weapon is being developed, every custom weapon slot is that weapon, and regular weapons are included too.

## Debug code

- Debug code (hooks and functions tagged `TEMP_*`) is committed while a mod is in development. When it is removed in a cleanup, its code is first copied into the debug bank at `tools/debug-bank/`: plain source files kept only so the code can be recovered later. They are not built and don't need to compile. Each entry notes what it was for, the hook addresses and toml entries it used, and the commit it was removed in.

## Branches and pull requests

- `dev` is the integration branch: mod branches start from `dev`, and their PRs go to `dev`.
- `main` only receives `dev` when I decide to; Claude doesn't open PRs to `main`.
- Pull requests always target the fork: `gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev` (on a fork, `gh` defaults to the parent repository).

## Folder layout

- `F:\Workspace\git\pd`: the main clone. `F:\Workspace\git\pd-wt`: the git worktree. The worktree's `game` folder is a junction to the main clone's, so both share the override files and the custom maps.
- `F:\Workspace\pd-clients\`: the test clients (table above). Each client's `assets` is a junction to its checkout's `game` folder.
- `F:\Workspace\pd-models\`: the gun models exported for Blender (`.glb`, `.json`, `images`).
- `F:\Workspace\pd-unpack\`: the game's files and textures unpacked with pdunpack (`files`, `tex`, `png`, `sheets`), used by the model, map and face tools.
- `F:\share\`: what goes to friends: the friends release ZIPs (`tools\Make Friends Release.bat` copies each new one there) and the installed copies used to test them.

## Where a mod's own context goes

- Not in this file. The plan, the design decisions and the results go to `docs/plans/<mod>.md`; its status and what I decided along the way go to Claude's memory.
- Anything unclear from memory or from instructions: clarify it, then update the memory, or this file if it is a general rule.

## Ground-rules

- While this project has been forked from another repository, this project is personal and UNDER NO CIRCUMSTANCES you should do anything that affects the project it has been forked from
- The fork is public. Photo faces are of real people: photos, face files and names stay out of git, PRs and commit messages, and ship only in the private friends ZIP. The same goes for the game's own files.
