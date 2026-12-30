# Autopilot test document

For `docs/plans/<name>-autopilot.md`. Its reader is a later session that runs the unattended matches without having seen the weapon being built, so it must stand alone. It says what to test and what counts as wrong; how to run it belongs to the autopilot workflow. The existing tool is described in `tools/test-scripts/README.md`, "Free play".

Keep it to what matters for this weapon. Things a short script already proved don't need repeating, unless they could break under load.

```markdown
# <Name>: autopilot tests

**Status:** not run yet. **Weapon:** 0x.., menu index .., branch or PR.

## The weapon in short
Both functions, and what it leaves in the world, in a few lines. Link to the plan.

## How the autopilot should use it
For the playbook in `src/pd_autopilot_weapons.h`.
| Action | Function | Aim at | Trigger and timing | Good distance |
|---|---|---|---|---|
Include the awkward uses: changing function mid-charge, firing at a wall, dying while it is active.

## What to test
| # | Priority | Situation | Why it could fail | What counts as wrong |
|---|---|---|---|---|

## Stress tests
| # | Setup (players, simulants, arena, how long) | Limit it pushes | What counts as wrong |
|---|---|---|---|

## What to record
Its things in the world to count on every PC, its states and how long each may last, and the log lines to look for.

## Known and accepted
Behaviour that looks wrong but isn't, so that it isn't reported.
```

**Situations worth considering**
- Many at once: everybody has it, with 8 simulants, on a small arena.
- Limits: explosions (six at a time), beams, objects, and messages in a short time.
- Matches in a row: nothing left over from the last one, also when it ended with the weapon active.
- The owner dies, leaves the match or is disarmed while it is active.
- Lag and lost messages: do all PCs still agree?
- Together with the weapons it interacts with: the Warden's barrier, the Swap Mine's teleport, Chronos's slowing, the Phantom's ghost.
- Arenas with doors, lifts, glass or large open views.
- Extreme F8 values that a host could choose.
