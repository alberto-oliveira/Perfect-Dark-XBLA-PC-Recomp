# Ragdoll rework

Branch `ragdoll-rework` (from `dev`, 2026-12-31). The first ragdoll is described in
[ragdoll.md](ragdoll.md); its hooks and its matrix maths are kept, its physics is replaced.

## Why

Bodies ended up in weird positions most of the time. Three causes, all in the first design:

1. **A body was 15 loose points** held at fixed distances. A point has no direction, so nothing stopped
   a knee from bending forwards, an elbow backwards, a head from turning round, or an arm from lying
   inside the chest.
2. **The limbs' own turning was made up** (the shortest turn from the old bone to the new one), so hands,
   feet and shoulders were twisted.
3. **The push at the start came from the death animation**, which multiplayer picks at random: a body
   shot from the front often fell forwards.

## Design

| Part | What it does |
|---|---|
| `src/pd_ragdoll_physics.h` | The physics. Knows nothing about the game, so it can also be built alone (the lab, below) |
| `src/pd_ragdoll.h` | Puts it into the game: skeletons, poses, hits, floors and walls, matrices |
| `tools/ragdoll-lab/` | Draws and measures hundreds of deaths in seconds, without the game |

**A body is 15 rigid parts** (pelvis, chest, head, three per limb), each with a mass, a place and an
orientation, solved with XPBD (Mueller et al. 2020): move every part freely for a small step, put right
whatever breaks a rule, read the speeds off what really moved. Forces are never computed, so it cannot
blow up. The rules:

- **Joints** hold together, and stay within a human body's limits: bend, sideways and twist, each with
  its own range. The ranges were checked against about 4,000 poses recorded in matches (the game's
  elbows are pure hinges, for example).
- **Muscles**: every joint is a spring towards a relaxed lying pose, a little different for each body.
  Strong at the moment of death, nearly gone after a second; the legs give way first. This is what makes
  a body buckle and fall instead of dropping like a string puppet, and what unfolds it on the floor.
- **Capsules** around the parts keep limbs out of each other, off the floor and out of walls.
- **Other bodies**: a body falls on top of the ones that already lie there. When one of those
  disappears (its owner respawns), whoever lay on it drops down.
- **Doors**: a closed door stops a falling body. One that closes on a body on its threshold goes through
  it (the game doesn't know the body is there); pushing it out would only bend it.
- **Edges**: a limb that lies across the edge of a step or a crate rests on the edge.
- **Coming to rest**: a body that lies there is slowed down from 2.3 s on and is still by 3.8 s at the
  latest. Simulants fade away from about 3 s on, so most of what is seen is the fall itself.

**The start.** The body takes over the last two poses it was drawn in, so a running character falls
running (never faster than a person: an animation can jump in its last frame). Then it gets the push of
what killed it:

- The PC that works a hit out knows its direction, damage and body part (`chr_damage`, r5 / f1 / r8). The
  part that was hit gets more of the push, so a shot in the shoulder turns the body.
- The other PCs only get the hit message (who, whom, how much): there the push goes from the attacker to
  the victim, on the chest.
- An explosion less than 40 ticks old within 5 m pushes every part away from it, the near ones harder.
  Nobody gets a message about somebody's own rocket, so this doesn't need a known hit.

**What follows the body.** The character's prop still follows the death animation that nobody sees.
Moving it could disturb the network and the respawns, so instead the three things the game shows at its
place are moved to the body: the blob shadow, the spreading blood, and the test whether it is on screen.
The game also draws a prop only when it sees one of the rooms the prop is registered in. So a body that
was thrown into another room is registered there (as the Drone is), or it would vanish. A body's own
rooms are looked up from its place every 15 ticks; walking out from the last ones, as the simulants do,
never forgets a room and ends with a full list of old ones, where no floor is found.

**Netplay.** As before, each PC works its bodies out by itself and nothing is sent. The same death can
end in a different pose on two PCs. Bodies don't block anything, so it doesn't matter.

**Cost.** About 0.1 ms a frame per moving body, and at most 90 collision questions a frame for all of
them together. `pd_ragdoll_max` limits how many move at once.

## Settings

`pd_ragdoll_push` (strength of the animation's movement) is gone. `pd_ragdoll_hit` replaces it: how hard
the killing hit pushes, 100 = as designed, 0 = the body just collapses. In the F8 panel, section
Ragdolls: "Push of the hit".

## Hooks

| Address | Function | For |
|---|---|---|
| 0x82111FF4 | chr_tick | once a frame (kept) |
| 0x82112DE4 | chr_tick, matrices made | the pose (kept) |
| 0x82128200 | chr_damage | the hit; shared with the custom weapons, now also passes r5 |
| 0x821274A0 | player-hit message | the hit on the other PCs; shared with Chronos |
| 0x82113AFC | chr_render | the shadow |
| 0x82164230 | splats_create | the blood |
| 0x8220F668 | pos_is_onscreen | the on-screen test, and the rooms |

## Tests

`ragdoll-looks`, `ragdoll-auto` and `film.py` needed the test code that was removed at the end: all of it is in
`tools/debug-bank/ragdoll-rework.cpp` and `ragdoll-rework-scenarios/`.

| Scenario | What it shows |
|---|---|
| `ragdoll-looks` | staged deaths (pistol front / back, shotgun, rifle, rocket) filmed from the side |
| `ragdoll-auto` | autopilots and simulants fight; `film.py` films the bodies, the logs give floors, joints and cost |
| `ragdoll-handson` | for the user's hands-on |

### Results of the scripted tests (2026-12-31)

- The lab, 200 deaths in each of 8 scenes: at most 7 of 200 end in an odd pose (stairs), and every body
  comes to rest. Before the edges and the calming down, 17-45% never did.
- Free play, 17 matches with 3 copies on 11 arenas (8 of them with 8 simulants and a slow connection, 3 with players
  leaving and coming back), and `sims-leave`: no crash, no body that failed. About 250 bodies at rest:
  none deeper than 3 units in a floor, joints never more than 0.1 apart.
- The limit on the starting speed and the longer wait between a hit and its death came after the first
  14 matches; the last 3, `sims-leave`, `ragdoll-looks` and `ragdoll-handson` ran with them.
- Cost in those: 0.2-0.5 ms a frame on average while bodies move, 1.6 ms in the worst frame, with 3-4
  bodies at once.
- A body can lie well above "the floor" the game reports: it lies on an object (crate, platform), which
  the game's floor query leaves out and its line test finds.

### The user's hands-on (2026-12-31)

"For all tests I did it looks pretty good": the settings stay at their defaults.
