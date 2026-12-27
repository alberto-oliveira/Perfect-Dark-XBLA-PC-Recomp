# TODO

Everything that is still open, in every mod: work in progress, bugs, tests, tuning and ideas.
Last checked: 2026-12-27.

**Keeping it up to date:** when an item is done, delete it in the same PR. A new mod adds what it leaves open.
The details stay in the linked docs; this file only says what is left. Claude doesn't start an item unasked.

## 1. In progress

- [ ] **Free play** (PR #60): review and merge. Then write its playbook for the Hydra and run a session with it.
- [ ] **Next friends release:** the friends have `0.9.1-mods.5`, which lacks Gemini and every weapon after it, and can crash the joined PCs when a match with simulants is left (fixed in `dev`). Build it and test the whole ZIP: `docs/friends-release-runbook.md`.

## 2. Bugs

Found by free play. Causes and how to reproduce them: `docs/research/free-play-findings.md` (comes with PR #60).

- [ ] **Drone: deploying a second one crashes the joined PCs**, every time. The cause is known and a trial fix worked. The one to fix first
- [ ] Chronos: the shooter's haste is carried into the next match (cause known)
- [ ] Phantom: a simulant's orb that only one PC sees (cause known)
- [ ] Phantom: an orb that leaves the arena never ends; with lag, one throw can make two orbs
- [ ] Swap Mine: a simulant can teleport under the level and fall for ever (cause partly known)
- [ ] Area 51: simulants get stuck in two or three places
- [ ] The renderer's memory grows with every match, most of all on Area 51 (cause known; the port's own renderer)

Found earlier.

- [ ] Arclight MKII: simulants can get through a beam. Cause and what to try: `docs/plans/thunder-fence.md`, "Open bug"
- [ ] PSG, Arclight MKII, Scorpion: a clip as large as all the ammo a player carries (only when raised in F8) leaves no spares. The Pulsar has the fix: `SpareMost` in `src/pd_pulsar.h`
- [ ] Crates of weapons without ammo are drawn but can't be taken
- [ ] A joined PC's Weapons menu shows its own slots, not the host's
- [ ] Simulants stall at the ladder of Spires' east roof
- [ ] A simulant that lost track of its target picks the same one again
- [ ] A Resolution other than 1280x720 crops the picture (from the original port; wants its own branch)

## 3. Tests never done

"By script" means Claude can check it from logs and pictures. "By hand" needs eyes, ears or feel. A test that fails
becomes a bug above.

### Three PCs: does the third one see it right?

These weapons were made on a PC that could only run two copies. By script, 3 copies.

- [ ] Charge Dart Rifle: the shot, the charge and the hold on a running player
- [ ] Warden: the barrier, its hits and its break
- [ ] PSG: the orb, the pull and the burst
- [ ] Arclight MKII: the emitters, the beams and the Overload

### Team games

The notes of these weapons say that teammates were never tried. By script, 3 copies, in one team game.

- [ ] Hydra: hops and marks skip teammates; a teammate near a marked enemy isn't struck
- [ ] Scorpion: a teammate in its cone isn't locked on
- [ ] Pulsar DD-4E: Proximity orbs don't go off for the shooter's teammates

### Single weapons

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

### Graphics and the game's own glitches

- [ ] The view sinking while running: the fix has not met the glitch yet. When it happens, look for `[fixes] the head animation gave a height` in the log; no such line means another cause (by hand, in normal play)
- [ ] Vulkan with the mods; every test so far used D3D12 (by script and by hand)
- [ ] What ambient occlusion costs at Render Scale 2 (by script)
- [ ] The two new rows in Settings > Graphics: how they look (by hand)

## 4. Tuning, by the user while playing

Claude leaves these numbers alone until the user gives new ones, then makes them the defaults.

- [ ] Hydra: the cells of a mark
- [ ] Gemini: the times of the bond (15 s), the mark (12 s) and Self-Bind (10 s)
- [ ] Charge Dart Rifle: the blur
- [ ] Pulsar DD-4E: the ricochets
- [ ] Custom weapons' tint: "a bit strong" (`pd_custom_tint_strength`, 60)

## 5. Ideas, none started

**Weapons**
- [ ] Pulsar DD-4E: a few refinements of the model (ask the user which)
- [ ] Push Gun: the knockback is measured (`docs/research/custom-weapons.md`); open question: which arenas have deadly drops
- [ ] More weapons from the parked mechanics (`docs/plans/mechanics-probes.md`)
- [ ] A weapon with the Hydra's first colours, obsidian and magenta (kept outside git, in `F:\Workspace\pd-models\hydra-v1-obsidian`)
- [ ] Simulants detonate their Detonator Crossbow bolts

**Look**
- [ ] Glow on a gun's coloured parts, drawn as the muzzle flash is
- [ ] A real muzzle light in the renderer
- [ ] A strafe animation for simulants

## 6. Parked by the user

- **Tower map** (branch `tower`): playable. It also holds fixes to the map tools that `dev` lacks.
- **Remote Turret** (branch `remote-turret`): on hold, the engine can't pose it on slopes.
- **Mods platform** (the code split into a core and one folder per mod): studied; the study is an untracked file on the main PC.
