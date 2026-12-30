---
name: weapon-design
description: The workflow for custom weapons in this Perfect Dark mod, from a loose idea to a merged PR - designing the mechanic with the user, code research, the plan, building it for netplay, modelling it in Blender, scripted tests, the final hands-on where the user judges it in the game and in Blender, and cleanup. Use it whenever the user wants a new weapon, brainstorms weapon ideas or mechanics, picks one up from docs/research/next-weapons.md or TODO.md, sends back a gun model they edited or marked in Blender, or wants to rework, rebalance, rename or give a new look to an existing custom weapon, even if they only say "let's do the spider next" or "I have an idea for a gun". Not for maps, characters, simulant behaviour or friends releases.
---

# Weapon design

`CLAUDE.md` holds the general rules (hands-on setup, branches, pull requests, the public fork). This skill adds the order of work for a weapon.

| Stage | Ends when |
|---|---|
| 1. Concept | The user has chosen the mechanic and its open questions |
| 2. Code research | Every question about the engine is answered, or marked as needing a probe |
| 3. Plan | The user approves `docs/plans/<name>.md` |
| 4. Build: mechanics and model, in parallel | Every rule passes its scripted test, and version 1 of the model is in the game with its textures |
| 5. Hands-on, in the game and in Blender | The user has nothing left to change |
| 6. Finish | The PR to `dev` is open |

Start at the stage the request is in. A new default value or a renamed gun needs only the change, a test and the docs. A new look for an existing gun is the model track alone.

**Standing permissions.** For weapon work the user has said yes to the following, so don't ask again. Here they replace the stricter rules in `CLAUDE.md`:
- Start and close test copies.
- Close copies of your own checkout that you didn't start: they are most likely forgotten ones. List them first and close them by process id, not by name. Leave the other checkout's copies alone, because another session may be testing with them; the two sets can run side by side.
- Commit each step once its scripted test passes, before the user's hands-on.
- Make version 1 of the model, shape and textures, and put it in the game without showing it first.

**Save the user's time for the end.** Everything in the game that needs their hands or eyes waits for one hands-on in stage 5. Before that, they are only needed for decisions. The model is judged there too, in the game and in Blender side by side.

## 1. Concept

The design is the user's, or made together from mechanics. Offer parts and choices rather than a finished weapon.

**Read first:** `docs/research/next-weapons.md` (ideas already picked), `docs/research/mechanics-probes.md` (proven mechanics, parked for future weapons), and `TODO.md`, "Ideas".

**Two guidelines**, to steer with and not to reject ideas with:
- **It explains itself through use.** A new player gets it without reading, even if some rules only show later.
- **It offers something interesting.** That can be a new mechanic or a twist on a known one: the Demolition Bow is a twist on remote mines. When an idea is close to an existing weapon, look for the twist instead of dropping it.

If an idea is weak on one of them, say so once, suggest a way to help it, and let the user decide.

**Questions that usually improve a design**
- Why use it instead of a normal gun? What can the victim do about it, and what do they see?
- Does it work in a small arena with little height? Most fights happen there.
- Do the two functions belong together? Gas, and the flare that lights it, explain each other.
- What happens with one enemy alone, with teammates, and to the shooter?

**Give the user** a short comparison of two to four options with your pick. Ask only what is theirs to decide: who gets hurt, what triggers what, the look's origin (below), the name. The name can wait until the end.

**The look's origin** is one of:

| Origin | Meaning |
|---|---|
| Carrington Institute, dataDyne, Maian, Skedar | Belongs with that faction's guns |
| Guest | Based on a weapon from another game, adapted to Perfect Dark's style, as the Charge Dart Rifle is from Turok 2. Model it from scratch: never copy the other game's files |

## 2. Code research

Find out whether and how the engine can do it before planning the build. This stage is reading only: no code changes, no copies started.

1. **Write the research plan** at the top of `docs/research/<name>.md`: the questions the design depends on, the riskiest first, and where to look for each. Typical ones:
   - Which PC decides it, and what must be sent? (`docs/handoff.md`, section 4)
   - Which game function does it today, and where can it be hooked?
   - Which of our weapons or parked mechanics already has the part?
   - Which skeleton has the right reload, hands and ammo supplies?
   - What are the limits: explosions, beams, ammo types, free numbers?
2. **Answer them** from the sources in `docs/handoff.md`, section 11: the addresses in `re-findings.md`, the N64 decomp, `tools/re`, our own code.
3. **Mark each answer** as tested by an earlier mod, read in the code, or a guess.
4. **Report** a verdict for each part, what the design should change, and what only a probe in the game can settle. Those probes become the first steps of the plan.

If an answer breaks the design, go back to the user with alternatives before planning.

## 3. Plan

Do this stage in plan mode (`EnterPlanMode`): nothing gets built before the user approves, and they get a clear prompt to approve it or send it back. Commit the research document first, because plan mode allows writing only the plan. Once approved, saving the plan as `docs/plans/<name>.md` is the first step of the build.

Write it from [references/plan-template.md](references/plan-template.md). The user reads it to decide, so how it plays comes before how it works.

- **Choose the skeleton for its animations.** The model is always made from scratch on an existing weapon's skeleton, which brings the reload and the hands.
- **Reserve numbers** using section 7 of `docs/handoff.md`. Check the other open branches too (`git branch -a --no-merged dev`), since two weapons built in parallel can take the same ones.
- **Make every balance number a `[host]` setting**, so the user can tune it in F8. Full health is 8.
- **List what depends on the model.** Mechanics are built and tested on a placeholder, so name the few exceptions and handle them once the model exists: where shots start, parts moved by code, lights on the gun, a reload with its own timing.
- **Plan both tracks**, and what each can do while the other waits.
- **Plan the tests and debug code:** a scripted test for each rule, and the `TEMP_<NAME>` logs and switches it needs.

The research document needs the weapon's feature branch. If it doesn't exist yet when stage 2 ends, ask whether to create it from `dev`.

## 4. Build

Two tracks run side by side. Bakes run in the background while you write or test mechanics. Neither track waits for the user. Don't measure frame rate during a bake, because it slows the game.

### Mechanics track

Read [references/build-checklist.md](references/build-checklist.md) first: every place a weapon is registered, and the traps.

The **placeholder** is the vanilla gun whose skeleton was chosen, with its own model.

1. The weapon on the placeholder: draw, fire, reload, change function, pickup, crates.
2. Probes left over from the research, then the mechanic, one rule at a time, the same on every PC.
3. Effects, sounds and texts.
4. Simulants: using it, and being hit by it.
5. The host's settings reaching the other PCs.

**Scripted tests, for each step**
- Test each rule both ways: with and without the condition that triggers it.
- Read the logs of every PC. Some crashes happen only on a joined one.
- Use three copies whenever a bystander matters.
- Test a defensive weapon against a simulant shooting the host's player too. The Warden passed every two-player test and then failed in the user's match.
- Sound, feel and on-screen texts can't be judged by script (`shot` leaves the texts out). Note them for the hands-on.

**The autopilot document.** Long unattended matches and stress tests are not part of this workflow; they get their own later. While building, collect what they should cover in `docs/plans/<name>-autopilot.md`, from [references/autopilot-template.md](references/autopilot-template.md). Add to it whenever you meet a limit, a fragile spot or a case that scripts can't reach.

### Model track

Read [references/model-and-look.md](references/model-and-look.md) first. In short:

1. Build the shape and judge it yourself from your own renders, against the plan's direction and the user's taste. Improve it until you would show it.
2. Bake the textures and judge them the same way.
3. Import the model into the game and settle the plan's model exceptions.
4. Check by script that it draws in first person, third person and on the floor, and through the reload. Look closely at the hands, and compare the game's pictures with Blender's.
5. Save the review file for the hands-on. Don't open it yet.

Ask the user during this track only about something the plan leaves open and that would be expensive to redo, such as a different skeleton.

If an approach fails, use the plan's fallback and say so. If there is none, ask instead of quietly changing the design.

## 5. Hands-on, in the game and in Blender

Once both tracks are done, run `<name>-handson` yourself, then send the user everything `CLAUDE.md` asks for in a test request. Set it up so that one person can judge it alone, with the other copies as targets.

**Open the model in Blender when you send the request**, so the user has both at once ([references/model-and-look.md](references/model-and-look.md), "The hands-on"). Each has its own job:
- **The game** shows how it works in practice: size, hands, movement, light.
- **Blender** is where they point out what must change, by marking the model, editing it, or in words.

**Ask about the model first**, since this is the first time they see it:
1. In first person: place, size, hands.
2. In third person: in another player's hands, and on the floor.
3. How it animates: draw, fire, every reload, change of function.

**Then how it plays:** without reading anything, is it clear what both functions do? Is it fair to the victim? Which F8 values feel right? The sounds, the name. Say what you could not check.

After each round, add a table to the plan (what the user asked for, how it was done), leave alone what they liked, and turn the values they settled on into the defaults. If a comment can be read two ways, ask. A changed model goes straight into the game again, and its new review file is opened with the next hands-on. If they ask for a new look rather than a fix, put two or three versions side by side in one Blender file and let them pick before it goes into the game.

## 6. Finish

Start only when the user says the weapon is done.

1. Move the `TEMP_*` code and the development scenarios to `tools/debug-bank/`. Keep `<name>-handson`, and any scenario that guards against a bug likely to return.
2. Rebuild and run the main rule tests again: the cleanup itself can break things.
3. Complete `docs/plans/<name>-autopilot.md` with the final numbers and rules.
4. Update the docs in the same PR:
   - `docs/plans/<name>.md`: status, final rules and numbers, what was never tested.
   - `docs/handoff.md`: the numbers taken (section 7) and the weapon's entry in section 8.
   - `docs/research/custom-weapons.md`: engine findings. New addresses go in `re-findings.md`.
   - `TODO.md`: remove what is done; add what stays open, including the autopilot tests, with a link to their document.
   - `packaging/README.txt` and `packaging/modpack.txt`.
5. Merge `dev` in if it has moved, look for clashes in `kList` and in the numbers, and rerun the main test if there were any.
6. Open the PR to `dev`: how it plays, how it is made, new hooks, what was tested by hand and by script, what was not.
7. Update memory with the status, the user's decisions, and any new taste or lesson.

If a lesson would help the next weapon, propose adding it to this skill. If the user wants a rule kept hidden, leave it out of the game's texts and the friends' guide, and mention that the plan and the PR are public before writing it there.
