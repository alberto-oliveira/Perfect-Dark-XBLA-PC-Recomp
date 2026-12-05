"""Shuttle test (TEMP, Spires refinement step R1): moving platforms and a drop link.

Not a map to play. It checks, before Spires is rebuilt around them:
  shuttle   Base's lift moving SIDEWAYS (Map.shuttle) across a 5 m gap between a
            west deck (y 0) and an east deck. Run 1 (both stops at y 0): the
            platform moves and the bots ride it, but they often walk into the gap
            while it is away, as if they judge "the lift is here" by height.
            Runs 2-3: players walking on fall: the platform stopped short of the
            deck (the model sat off its pad on x). Now the platform is fitted to
            its pad (XTOPADBOUNDS), 280 x 160, and reaches into both decks. Two
            lanes, each with its stops at different heights:
              lane A (z -300): east deck at y 60
              lane B (z  300): east deck at y 150
            RESULT: players aren't carried sideways (run 4): now both lanes are
            lifts in the gap, rising from y 0 to the east deck's height.
  drop      a ledge 3 m up on the west deck, NO way down but the one-way drop
            link (Map.drop) off its edge: the bots spawn up there.
The gap's floor (y -400) is safe, with a ladder back up, so tries can repeat.
The folder name sorts after "spires": Spires keeps Arena row 28, this is row 29
(stage 63).

Coordinates: +x = east, +z = north, 1 unit = 1 cm.
"""
from pdmap.geom import Map

GAP = 250                          # the decks end at x = -GAP and +GAP
TEX = dict(floor=0x723, wall=0x24F, stone=0x271, deck=0x13E, steel=0x715, dark=0x281)
LANES = ((-300, 60), (300, 150))   # (z, the east deck's height)

MAP = Map("Shuttle Test")
MAP.sky = "aurora"

hall = MAP.room("hall", (-1600, -400, -600), (1600, 900, 600), floor=TEX["dark"], wall=TEX["wall"],
                ceiling=None, ambient=(70, 76, 84))
hall.light((-900, 700, 0), (255, 240, 220), 1800)
hall.light((900, 700, 0), (200, 225, 255), 1800)
hall.light((0, -200, 0), (60, 120, 100), 1200)

# the west deck (y 0) and the ledge on its north-west corner (y 300), side by side
hall.block((-1600, -60, -600), (-GAP, 0, 250), tex=TEX["stone"], top=TEX["deck"])
hall.block((-900, -60, 250), (-GAP, 0, 600), tex=TEX["stone"], top=TEX["deck"])
hall.block((-1600, -400, 250), (-900, 300, 600), tex=TEX["stone"], top=TEX["floor"])
# the east decks, one per lane, and the shuttles
hall.block((GAP, -400, -600), (1600, 60, 0), tex=TEX["stone"], top=TEX["deck"])
hall.block((GAP, -400, 0), (1600, 150, 600), tex=TEX["stone"], top=TEX["deck"])
# Run 4: a sideways platform carries the bots but NOT players (the player
# stays put while it slides away). So now each lane's gap holds a platform as
# big as the gap that rises from the west deck's height to the east deck's.
for z, y in LANES:
    MAP.shuttle((0, 0, z), (0, y, z), size=(2 * GAP, 160))
# the ladder out of the gap, up the west deck's end
hall.block((-GAP - 10, -400, -60), (-GAP, -60, 60), tex=TEX["stone"])
hall.ladder((-GAP + 4, -400, -50), (-GAP + 4, 0, 50), top=(-GAP - 80, 0, 0), face="+x")

# the drop: off the ledge's south edge onto the deck
MAP.drop((-1250, 300, 290), (-1250, 0, 150))

# spawns on the ledge (the bots start up there), two on the east decks
for x in (-1500, -1350, -1150, -1000):
    MAP.spawn((x, 300, 450), 180)
MAP.spawn((1200, 60, -300), 90)
MAP.spawn((1200, 150, 300), 90)
MAP.weapon((-1300, 0, -300))
MAP.weapon((1300, 60, -300))
