# TODO

Everything that is still open, in every mod: work in progress, bugs, tests, tuning and ideas.
Last checked: 2026-12-28.

**Keeping it up to date:** when an item is done, delete it in the same PR. A new mod adds what it leaves open.
The details stay in the linked docs; this file only says what is left. Claude doesn't start an item unasked.

## 1. In progress

- [ ] The gas weapon (branch `gas-weapon`): `docs/plans/gas.md`
- [ ] Research for the next weapons (branch `mechanics-research`): Hanging Volley + Echo Gun, Hijack, flammable gas, the "don't look" spider, Blackout. Findings: `docs/research/next-weapons.md`. The in-game checks all pass (section 8). Left: the designs, with the user; then the `TEMP_PROBE` code to `tools/debug-bank/`

## 2. Bugs

- [ ] Every message of the game that arrives twice is probably handled twice, hits too. Seen for thrown weapons (fixed: `src/pd_throws.h`), with 5-15% loss; shots that make a projectile too (fixed there as well). Hits were not looked into
- [ ] Swap Mine: a simulant can fall under the level after a teleport (very rare). A safety net is in, but has not met the case yet: look for `fell out of the level` in the host's log. `docs/research/free-play-findings.md`, 14
- [ ] Gemini: the frame rate drops with two or more bonds out (49 and 39 instead of 60, three copies on one PC), probably the cord. Same document, 11. The user's idea (2026-12-27): no cord, but a mark over each bound fighter's head, one orange and one blue, without showing who is bound to whom. To decide: a half-second flash of the cord as the bond forms and at the death shock, and the partner's mark through walls. Then play the Gemini stress match again. Switched off since `0.9.1-mods.6` (`kSwitchedOff` in `src/pd_custom_weapons.h`): take its number out to work on it, and put it back in the guide and in `packaging/README.txt` when it ships again
- [ ] Demolition Bow: with lag, a bolt can stay on one PC only (to look at, nothing more). Same document, 12
- [ ] Arclight MKII: simulants can get through a beam. Cause and what to try: `docs/plans/thunder-fence.md`, "Open bug"
- [ ] PSG, Arclight MKII, Scorpion: a clip as large as all the ammo a player carries (only when raised in F8) leaves no spares. The Pulsar has the fix: `SpareMost` in `src/pd_pulsar.h`
- [ ] Charge Dart Rifle: a simulant showed as stunned for 3.4 s on both joined PCs, but not on the host (free play 20261227-205948, chain-01, match 4, 21:06:46, no lag; seen once, cause unknown)
- [ ] Crates of weapons without ammo are drawn but can't be taken
- [ ] A joined PC's Weapons menu shows its own slots, not the host's
- [ ] Drone: deployed with your nose against a wall, it has no room ahead and fills the view for a moment (seen in `drone-replace`)
- [ ] Simulants stall at the ladder of Spires' east roof
- [ ] A simulant that lost track of its target picks the same one again
- [ ] A closed game can stay behind as a process without a window, and hold ports 1000 and 1001: the next start then can't play with everyone (seen on a friend's PC, 2026-12-27; `docs/friends-release.md`, "When only one friend can join"). Suspect, not confirmed: logs that end with `Execution complete` and then `[crash] the game stopped itself (abort)`. To do: make the process always end on quit
- [ ] Nothing on screen says that ports 1000 and 1001 are taken, only the log does. A banner should
- [ ] The game reads only the first 255 characters of its command line (`Utf8` in `src/perfect_dark_app.h`), so a long `-ExtraArgs` loses its last mod settings without a word
- [ ] A Resolution other than 1280x720 crops the picture (from the original port; wants its own branch)

## 3. Tests never done

"By script" means Claude can check it from logs and pictures. "By hand" needs eyes, ears or feel. A test that fails
becomes a bug above.

### Three PCs: does the third one see it right?

These weapons were made on a PC that could only run two copies. By script, 3 copies.

- [ ] Charge Dart Rifle: the shot, the charge and the hold on a running player
- [ ] Warden: the barrier, its hits and its break
- [ ] PSG: the orb, the pull and the burst
- [ ] The new models of the Demolition Bow, Swap Mine and Longshot, in hand and on the floor (the Drone was run with 3)
- [ ] Arclight MKII: the emitters, the beams and the Overload

### Team games

The notes of these weapons say that teammates were never tried. By script, 3 copies, in one team game.

- [ ] Hydra: hops and marks skip teammates; a teammate near a marked enemy isn't struck
- [ ] Scorpion: a teammate in its cone isn't locked on
- [ ] Pulsar DD-4E: Proximity orbs don't go off for the shooter's teammates
- [ ] Gas weapon: a teammate's gas neither poisons nor burns

### Single weapons

**Gas weapon**
- [ ] The Drone's shots light the gas (in the code; it didn't fire in the test)

**Hydra**
- [ ] A simulant shoots at a raised Warden barrier (by script)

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

- [ ] Hydra: the cells of a mark, then the damage
- [ ] Charge Dart Rifle: the blur
- [ ] Pulsar DD-4E: the ricochets
- [ ] Custom weapons' tint: "a bit strong" (`pd_custom_tint_strength`, 60)

## 5. Ideas, none started

**Weapons**
- [ ] Pulsar DD-4E: a few refinements of the model (ask the user which)
- [ ] Push Gun: the knockback is measured (`docs/research/custom-weapons.md`); open question: which arenas have deadly drops
- [ ] More weapons from the parked mechanics (`docs/plans/mechanics-probes.md`)
- [ ] A weapon with the Hydra's first colours, obsidian and magenta (kept outside git, in `F:\Workspace\pd-models\hydra-v1-obsidian`)
- [ ] Simulants detonate their Demolition Bow bolts

**Look**
- [ ] Glow on a gun's coloured parts, drawn as the muzzle flash is
- [ ] A real muzzle light in the renderer
- [ ] A strafe animation for simulants

## 6. Parked by the user

- **Tower map** (branch `tower`): playable. It also holds fixes to the map tools that `dev` lacks.
- **Remote Turret** (branch `remote-turret`): on hold, the engine can't pose it on slopes.
- **Mods platform** (the code split into a core and one folder per mod): studied; the study is an untracked file on the main PC.
