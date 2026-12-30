# Plan template

For `docs/plans/<name>.md`. Good examples: `docs/plans/gas.md` (two ammo supplies, a thing left in the world) and `docs/plans/hydra.md` (charge, chains, marks). Drop a section that has nothing to say. Keep the plan as the weapon's history: later rounds are added below, and the status line says which part counts.

```markdown
# <Name>: <what it is, in one line>

**Status:** <planned / in progress / finished, date, branch>

## Context
What the user wants and where the idea came from.
**Your decisions:** a list, so that nobody reopens them.

## How it plays
| | 1st function | 2nd function |
|---|---|---|
| Does | | |
| Ammo | | |
| Best at | | |

**Rules:** who is hurt (enemies, teammates, the shooter), walls, limits, time-outs, death of the
shooter or victim, who gets the kill.
**What people see:** the shooter, the victim, a bystander.
**Counterplay:** what the victim can do.
**Alone against one enemy:** what is left of the weapon.

**Starting values:** all `[host]` settings `pd_<name>_*`, also in F8 (full health = 8)
| Setting | Start |
|---|---|

## The skeleton and the placeholder
Which vanilla gun gives the skeleton and animations, why, and which one gives the rules underneath.
Its own model is the placeholder until ours is ready.
**Depends on the model:** the few mechanics that must wait for it.
**Fallback:** what happens if it doesn't work.

## The model
Origin (Carrington Institute, dataDyne, Maian, Skedar, or a guest from another game), signature shape,
colours, how it differs from the skeleton's gun, what on it shows its state, what the hand does in the reload.

## How it works
Which PC decides each thing, what is sent, and what every PC works out by itself.
| For | Reused code |
|---|---|
**Files:** new and changed.
**Numbers:** weapon, menu index, files, textures, texts, ammo type, channel, explosion row, rules key.

## Proven and new
From the code research (`docs/research/<name>.md`).
| Piece | tested / read in the code / guess |
|---|---|

## Steps
**Mechanics, on the placeholder**
| # | Step | Scripted test (copies) |
|---|---|---|

**Model, in parallel**
| # | Step | Checked by |
|---|---|---|
| | Shape and textures, version 1 | Claude's renders |
| | Into the game, and what depends on the model | script |
| | The hands-on | you, in the game and in Blender |

**Both done:** the hands-on, your changes, cleanup and docs, PR to `dev`.

**Main risks:** each with the step that settles it and the fallback.
**Debug code (`TEMP_<NAME>`):** the logs, forced states and effects that stay on for screenshots.

## Verification
The command for the scripted runs, and what they can't judge.
**Your hands-on, at the end:** command, number of copies, arena, whether one person can do it alone, numbered
questions: the model in first and third person and its animations first, then how it plays.
**Left for the autopilot:** link to `docs/plans/<name>-autopilot.md`.
```

Added after each round:

```markdown
## Version <n>, after the <nth> hands-on (<date>)
| # | What the user asked | How |
|---|---|---|
**Numbers chosen**, with the reason when it isn't obvious.
**Checked by script:** ... **Not checked:** ...
```
