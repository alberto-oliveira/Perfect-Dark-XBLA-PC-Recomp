# Pending tests

What was never tested, in every mod. Collected on 2026-12-27 from the plans, `docs/handoff.md` and the session
notes. Tick an item, or delete it, once it is tested, and note a failure in that mod's plan. New mods add what
they leave open.

"By script" means Claude can check it from logs and pictures. "By hand" needs eyes, ears or feel.

## 1. Three PCs: does the third one see it right?

These weapons were made on a PC that could only run two copies. By script, 3 copies.

- [ ] Charge Dart Rifle: the shot, the charge and the hold on a running player
- [ ] Warden: the barrier, its hits and its break
- [ ] PSG: the orb, the pull and the burst
- [ ] Arclight MKII: the emitters, the beams and the Overload

## 2. Team games

The notes of these weapons say that teammates were never tried. By script, 3 copies, in one team game.

- [ ] Hydra: hops and marks skip teammates; a teammate near a marked enemy isn't struck
- [ ] Scorpion: a teammate in its cone isn't locked on
- [ ] Pulsar DD-4E: Proximity orbs don't go off for the shooter's teammates

## 3. Single weapons

**Hydra**
- [ ] A simulant shoots at a raised Warden barrier (by script)
- [ ] Tuning: the cells of a mark, then the damage, in real matches (by hand)

**Scorpion** (by script)
- [ ] A salvo at three different targets
- [ ] The shooter dies while guiding a salvo
- [ ] A disarm makes them drop it
- [ ] How many packs a pickup gives
- [ ] The three-pronged model on the floor

**PSG** (by script, but the edge by hand)
- [ ] A running player escapes at the edge of the pull
- [ ] A simulant dies in the burst
- [ ] The kill is credited on the scoreboard
- [ ] The gun on the floor

**Arclight MKII** (by script)
- [ ] A beam across a real doorway, with the door opening and closing
- [ ] A simulant dragged into a beam by a PSG
- [ ] The gun on the floor
- [ ] The frame rate with many beams

**Others**
- [ ] Charge Dart Rifle: change function while charging (by script)
- [ ] Warden: a simulant reloads after its barrier breaks (by script)
- [ ] Phantom: die in the middle of a reload (by script)
- [ ] Chronos and Stalker: their new models as pickups on the floor (by script)

## 4. Graphics and the game's own glitches

- [ ] The view sinking while running: the fix has not met the glitch yet. When it happens, look for `[fixes] the head animation gave a height` in the log; no such line means another cause (by hand, in normal play)
- [ ] Vulkan with the mods; every test so far used D3D12 (by script and by hand)
- [ ] What ambient occlusion costs at Render Scale 2 (by script)
- [ ] The two new rows in Settings > Graphics: how they look (by hand)

## 5. After other work is done

- [ ] Free play (PR #60, not merged yet): write a playbook for the Hydra, then run a session with it
- [ ] The next friends release: a full test of the ZIP (`docs/friends-release-runbook.md`). It will be the first one with every weapon since Gemini

## Not tests: known bugs

These are found and explained, and wait for a fix, not a test:
- Simulants get through an Arclight MKII beam: `docs/plans/thunder-fence.md`, "Open bug".
- The seven bugs that free play found, first of all the Drone whose replacement crashes the joined PCs: `docs/research/free-play-findings.md` (comes with PR #60).
- The rest: `docs/handoff.md`, section 10.
