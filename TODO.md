# TODO

Everything that is still open, in every mod: work in progress, bugs, tests, tuning and ideas.
Last checked: 2027-01-01.

**Keeping it up to date:** when an item is done, delete it in the same PR. A new mod adds what it leaves open.
The details stay in the linked docs; this file only says what is left. Claude doesn't start an item unasked.

## 1. In progress

- [ ] **Map workflow** (branch `map-workflow`, `docs/plans/map-workflow.md`): the browser viewer with notes, TrenchBroom maps and texture fitting are done, with the Tower as the first map. Left: the user's reviews of the Tower (viewer, then TrenchBroom), `tower-handson`, cleanup, PR
- [ ] **Tower, simulants:** one that was punched dizzy can stay put for a minute after it wears off (Hall 3, by the elevator; seen twice in five matches), and they get caught fighting in the 80 cm gap behind Hall 1's stairs. Also measure the frame rate again with nothing else open (`custom-tower-weight`)
- [ ] The next weapons from the research: Hanging Volley + Echo Gun, Blackout. Findings: `docs/research/next-weapons.md`. The in-game checks all pass (section 8; their code is in `tools/debug-bank/weapon-probes/`). Left: the designs, with the user

## 2. Bugs

- [ ] Every message of the game that arrives twice is probably handled twice, hits too. Seen for thrown weapons (fixed: `src/pd_throws.h`), with 5-15% loss; shots that make a projectile too (fixed there as well). Hits were not looked into
- [ ] Swap Mine: a simulant can fall under the level after a teleport (very rare). The safety net missed a case on Grid (2026-12-31): it only watches for half a second, probably too short for that one. `docs/research/free-play-findings.md`, 14
- [ ] Argos R1, Pulsar DD-4E, Toxious N5: what they shoot may pass through high walls and ceilings in rooms that the PC flying it hasn't seen lately, as the Hunter's beetle did. Likely cause of Argos' bug 3, below. Not tested. The cure is one line in each weapon's tick: `RicoLoadsRooms` in `src/main.cpp`
- [ ] The custom weapons other than the Hunter remember every message number of a match (`g_seen`), and the numbers start over after 65535: in a very long match, messages could be thrown away. The Argos sends the most. The cure: `netmsg::Seen`, as in `src/pd_beetle.h`
- [ ] Argos R1: with packet loss, a spider can be missing on one PC, or its chase not shown there. Same file, bug 2
- [ ] Argos R1: a few spiders fall through the floor and are lost (about 1 in 200). Same file, bug 3
- [ ] Argos R1: a Watcher whose lift or door leaves hangs in the air while someone looks at it. Same file, bug 4
- [ ] Phantom: whoever was the ghost when a match ended shows as one for a second in the next. `docs/research/free-play-findings.md`, 16
- [ ] Swap Mine: one of a simulant's mines was missing on a joined PC for 70 s, without lag (seen once). Same file, 17
- [ ] Arclight MKII: simulants can get through a beam. Cause and what to try: `docs/plans/thunder-fence.md`, "Open bug"
- [ ] Demolition Bow: with packet loss, one PC can miss a bolt that hasn't gone off yet (17 against 16 for 13.7 s in one free play match on Grid with 1% loss, 2026-12-29). Not looked into
- [ ] Pulsar DD-4E and Shredder: the game gives the top of a crate as the way ANY side of it faces, so what bounces off a crate's side should climb it. Seen with glass, where it is fixed; not looked at with crates
- [ ] Arclight MKII: a fence can join through a thin wall, by the edge of Felicity's window: the game's line test sees that wall from one side only. To do: `PdFenceLink` in `src/main.cpp` tests the line both ways
- [ ] Swap Mine and the Phantom's punch: their explosions take their rooms from the game's own list, not from `ExplodeAt` (`src/main.cpp`), which puts the right one first where rooms overlap. Probably fine, never tested in such a place (Felicity's corridor; `argos-shared` in `tools/debug-bank/argos-scenarios/` shows how)
- [ ] PSG, Arclight MKII, Scorpion: a clip as large as all the ammo a player carries (only when raised in F8) leaves no spares. The Pulsar has the fix: `SpareMost` in `src/pd_pulsar.h`
- [ ] Charge Dart Rifle: a simulant showed as stunned for 3.4 s on both joined PCs, but not on the host (free play 20261227-205948, chain-01, match 4, 21:06:46, no lag; seen once, cause unknown)
- [ ] Charge Dart Rifle: with lag, its coil can stay drawn on one joined PC for as long as the match lasts (90 s, free play 20261230-204519). Cause: `g_coils` in `src/pd_dart.h` ends only with the "off" message, and an "on" that comes late or twice lights it again. The CI Rogue's beam had the same; there it also ends when nobody speaks of it for 1.5 s
- [ ] A joined player whose music is picked again in the first ten seconds of a match (an early death did it) has the game stand still for up to 3 s: `PdMpChooseTrack` in `src/main.cpp` waits 1.5 s for the host's pick, twice
- [ ] Swap Mine: a mine that stuck on the thrower's PC fell on past the wall on the two others (free play 20261230-203440, match 4, 20:41:17, no lag; seen once)
- [ ] A player who leaves the match while dead isn't noticed by `PdHasLeft` (`src/main.cpp`): their orbs, spiders and turned devices stay
- [ ] The graphics driver stopped and was reset by Windows twice on 2026-12-30 (15:48 and 21:27, `nvlddmkm` 153 and `Display` 4101 in the event log). Every open copy, of both checkouts, crashed at that moment (`guest lr 8226280C`). Unknown: whether the game causes it or five copies and Blender on one card are too much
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
- [ ] Toxious N5: a teammate's gas neither poisons nor burns

### Single weapons

**CI Rogue**
- [ ] By hand: a turned spider's blue light, and how it feels to turn or snatch one

**Hunter** ("Beetle" in the code)
- [ ] A match in teams: Prowl's own shots leave teammates alone (by script)
- [ ] How Beetle Eyes looks in arenas other than Felicity (by hand)
- [ ] The CI Rogue can't take or turn the beetle: decide whether it should

**Toxious N5**
- [ ] The Drone's shots light the gas (in the code; it didn't fire in the test)

**Hydra**
- [ ] A simulant shoots at a raised Warden barrier (by script)

**Scorpion** (by script)
- [ ] A salvo at three different targets
- [ ] The shooter dies while guiding a salvo
- [ ] A disarm makes them drop it
- [ ] How many packs a pickup gives
- [ ] The three-pronged model on the floor

**Glass** (by script; the rest passed, `docs/plans/glass.md`)
- [ ] The PSG's pull with its glass setting on and off (its burst was tested)
- [ ] The Hydra's and the Arclight's lightning on Grid's glass floor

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

- [ ] The view sinking while running: its cause (a made-up head height as an animation starts) is fixed with the players' height (PR #79), so it should be gone. If it still happens, look for `[fixes] the head animation gave a height` in the log; no such line means another cause (by hand, in normal play)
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
- [ ] The user's other idea for the Hunter: a beetle that clings to the nearest player and bursts in lasers, without flames, when another enemy comes near; it hurts both (`docs/plans/beetle.md`, round 3)
- [ ] The view through something of ours that hangs in the arena (the Hunter's Beetle Eyes) for another weapon

**Maps**
- [ ] A kit of parts cut from the original arenas (doors, pillars, wall panels), to place in TrenchBroom
- [ ] The Atrium and Spires as `.map` files, with their textures fitted: about 65% of their surface is at a size Rare never used
- [ ] `to_map.py` leaves out shuttles (platforms that move sideways)

**Look**
- [ ] Glow on a gun's coloured parts, drawn as the muzzle flash is
- [ ] A real muzzle light in the renderer
- [ ] A strafe animation for simulants

## 6. Parked by the user

- **Remote Turret** (branch `remote-turret`): on hold, the engine can't pose it on slopes.
- **Mods platform** (the code split into a core and one folder per mod): studied; the study is an untracked file on the main PC.
