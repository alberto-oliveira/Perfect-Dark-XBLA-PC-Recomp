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

Known gap: in a match with simulants one got through another's fence once; players never did in the tests.

Findings:
- A gun's shine in the first person comes from its material's `_eNN` (how strongly it mirrors): above about 20 it
  washes a dark texture out to grey. The third-person model has none.
- A flat face bakes as one tone. `gun_kit.py` `polished` paints slanting bands of light over it, as the game's own
  guns have; `lamp` makes lights with a pale core and puts real lamps over them for the bake.
