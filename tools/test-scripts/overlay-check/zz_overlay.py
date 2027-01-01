"""A room that shows what the exporter does with see-through and mirrored textures.

  python tools/maps/export.py tools/test-scripts/overlay-check/zz_overlay.py
  (then the scenario overlay-check; delete game/DataFiles/custom_maps/zz_overlay after it)
"""
from pdmap.geom import Map

MAP = Map("Overlay check")
r = MAP.room("room", (-600, 0, -600), (600, 400, 600), floor=0x723, wall=0x24F, ceiling=0x960)
for x in (-300, 300):
    r.light((x, 350, 0), (255, 245, 230), 1400)
r.overlay((-500, 80, 600), (-180, 300, 600), 0x1AB, "-z")      # a graffiti on the north wall
r.overlay((180, 80, 600), (400, 300, 600), 0x928, "-z")        # a second overlay texture
r.overlay((-100, 0, 100), (100, 0, 300), 0xD2, "+y")           # a stain on the floor
r.overlay((-120, 0, 450), (120, 240, 450), 0x79, "-z")         # a see-through surface standing free
r.block((-560, 0, -200), (-360, 200, 200), tex=0x6B)           # mirrored both ways, over several pieces
MAP.spawn((0, 0, -450), 0)
MAP.spawn((450, 0, -450), 0)
MAP.weapon((450, 0, 0))
