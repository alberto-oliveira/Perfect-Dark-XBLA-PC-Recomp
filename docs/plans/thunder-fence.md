# The Thunder Fence ("Arclight MKII" in the game)

**Done 2026-12-27:** both hands-ons OK, cleaned up. The game calls it the Arclight MKII since then; its code,
settings and files keep the old name.

Designed and planned together with the PSG: see `docs/plans/psg.md`, "Weapon 2: the Thunder Fence", and
its steps 7-15. This file gets the fence's results and findings.

## After the first hands-on (2026-12-26)

The plan's version was changed on these points; what the code does now:

| | Before | Now |
|---|---|---|
| Emitter ("node" in the code) | A spike | A small mine with an antenna, which rises once the mine sticks |
| Fence | A curtain, 200 high from the floor | One beam from antenna to antenna. It stops whoever's body it meets, so one can walk under a high beam |
| How many | 4 out, the oldest burns out; clip 8, 24 carried | 3 out, clip 3, 12 carried; a 4th shot blows up the three before it |
| An emitter that is shot, too old or replaced | Vanishes with a spark | Blows up: 1.5 damage to enemies within 130 (`pd_fence_blast`, `pd_fence_blast_reach`) |
| Overload | Lightning along the fences | The antennas pull lightning down, each emitter sends out a wave as wide as it hurts (150) and explodes; the beams flare, the jumps stay |
| Gun | Red insulators, brass, a carousel | Black gunmetal and brushed steel, two rails, a flat magazine with the three mines |
| Settings | `pd_fence_height` | Gone |

After the second hands-on (2026-12-27): the beam is one thick and one thin arc with fewer pieces (it was two of
each), to go easier on slower PCs.

Findings:
- A gun's shine in the first person comes from its material's `_eNN` (how strongly it mirrors): above about 20 it
  washes a dark texture out to grey. The third-person model has none.
- A flat face bakes as one tone. `gun_kit.py` `polished` paints slanting bands of light over it, as the game's own
  guns have; `lamp` makes lights with a pale core and puts real lamps over them for the bake.

## How it stops people, and the open bug (written 2026-12-26, from the sessions, their logs and the code)

**Players** (`PdFenceWalk`, at bwalk_try_delta_nopush's entry, 0x82102520, on the walker's own PC)
- `Clip` takes out only the part of the step that goes into the beam, so one slides along it.
- Nobody gets trapped: the distance to keep is the smaller of 34 units and where they are now. Someone a beam appears on isn't thrown out, and can always leave on their side.
- The shock back must replace the walk step for 12 60ths of a second, once a frame. With knockback alone, holding forward cancelled it.
- `fence-block`: straight, at an angle, pressing for 3 s and from the other side, no player got through.

**The same beams on every PC**
- An emitter's message says where it sticks. Beams are never sent: each PC pairs the emitters itself (`PdFenceLink`: same owner, in reach, no wall) and looks again now and then, for doors.
- The victim's PC stops its own player and says so. The owner's PC decides the Overload.

**What went wrong on the way**
- One shot counted as two hits, because it draws two beams: now one hit per shooter, emitter and tick.
- `ShredWantTextures` reads exactly three textures: fewer crashed. Repeat one if there is only one.
- The wrong template mesh (0x9D6) left the Devastator's own gun showing; 0x9DD is right.

**Open bug: a simulant can get through a beam.** Seen once in the final version (`fence-sims`, 38 touches), far from the beam's ends.
- It ran at least 840 units a second, 14 per 60th; `PdFenceStopsBot` reckons with 8 (`kRun`). At that speed a step outruns the look-ahead below about 27 frames a second. Likely the cause, not proven: the frame time wasn't logged.
- A second hole, seen in the code: `PdFenceStopsBot` returns true only while a simulant is being shocked back. When it has only clipped the speeds, `PdSimsMove` goes on, and a sidestep overwrites them.
- To try, in order: let a clip win over the sidestep; measure the real step instead of reckoning with 8; as a safety net, put a simulant back that changed sides without going round an end. `tools/debug-bank/thunder-fence.cpp` has the CROSSED log to check it with: add the frame time and the speeds.

**Never tested:** a third PC watching; a real doorway; a simulant dragged into a beam by a PSG; the gun on the floor.
