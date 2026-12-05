"""Top-down preview of a map: floors shaded by height, walls, spawns,
weapons and the bots' waypoint links. For checking a layout by eye."""
import math

from .geom import FLOOR, WALL, BARRIER
from . import png


def render(m, faces, points, links, path, size=900):
    xs = [p[0] for f in faces for p in f.pts]
    zs = [p[2] for f in faces for p in f.pts]
    x0, x1, z0, z1 = min(xs), max(xs), min(zs), max(zs)
    span = max(x1 - x0, z1 - z0) or 1
    scale = (size - 40) / span
    c = png.Canvas(size, size)

    def P(x, z):
        # North (+z) up. PD's world is mirrored compared with a usual map: facing
        # north in the game, +x is on your LEFT. So +x goes left here too, and
        # the preview matches what you see in the game (and its radar).
        return int(20 + (x1 - x) * scale), int(20 + (z1 - z) * scale)

    floors = sorted((f for f in faces if f.collide == FLOOR), key=lambda f: max(p[1] for p in f.pts))
    ys = [p[1] for f in floors for p in f.pts] or [0]
    ylo, yhi = min(ys), max(ys)
    for f in floors:
        y = sum(p[1] for p in f.pts) / len(f.pts)
        k = 0.25 + 0.75 * ((y - ylo) / (yhi - ylo) if yhi > ylo else 1)
        col = (200, 40, 40) if f.die else (int(70 * k), int(120 * k), int(170 * k))
        pts = [P(p[0], p[2]) for p in f.pts]
        # scanline fill of the convex polygon
        ys_ = [p[1] for p in pts]
        for yy in range(min(ys_), max(ys_) + 1):
            xs_ = []
            for i in range(len(pts)):
                (ax, ay), (bx, by) = pts[i], pts[(i + 1) % len(pts)]
                if ay != by and min(ay, by) <= yy <= max(ay, by):
                    xs_.append(ax + (bx - ax) * (yy - ay) / (by - ay))
            if len(xs_) >= 2:
                c.rect(int(min(xs_)), yy, int(max(xs_)) + 1, yy + 1, col)
    for f in faces:
        if f.collide in (WALL, BARRIER):
            pts = [P(p[0], p[2]) for p in f.pts]
            for i in range(len(pts)):
                c.line(*pts[i], *pts[(i + 1) % len(pts)], (235, 235, 235))
    for i, js in links.items():
        for j in js:
            if j > i:
                c.line(*P(points[i][0], points[i][2]), *P(points[j][0], points[j][2]), (90, 90, 90))
    for p in points:
        x, y = P(p[0], p[2])
        c.rect(x - 1, y - 1, x + 2, y + 2, (150, 150, 150))
    for (p, facing) in m.spawns:
        x, y = P(p[0], p[2])
        c.rect(x - 4, y - 4, x + 5, y + 5, (60, 220, 90))
        a = math.radians(facing)
        c.line(x, y, int(x - 12 * math.sin(a)), int(y - 12 * math.cos(a)), (60, 220, 90))
    for (p, crate) in m.weapons:
        x, y = P(p[0], p[2])
        c.rect(x - 4, y - 4, x + 5, y + 5, (240, 200, 40))
    c.save(path)
