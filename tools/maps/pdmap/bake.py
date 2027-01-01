"""A better light bake for a map's vertex colours (lighting plan step 6).

build.light_vertex lights a vertex from its room's ambient and the lights of its room
and the rooms next to it, by distance and angle, but light goes through walls. When a
map asks for it (Map.bake, a Bake), the vertices are lit here instead, with ray tests
against the map's own drawn faces:
  - shadows: a light only reaches a vertex if nothing drawn is in between (a shadowed
    vertex keeps a little of it, `shadow_keep`, so shadows aren't pitch black);
  - a sun (optional): a light from one direction, from far away, that reaches only what
    sees the sky that way (an open roof, a glass skylight, a doorway);
  - corner occlusion: `ao_rays` short rays into the half-space above the vertex; the more
    of them hit something within `ao_dist`, the less ambient light (and, half as much,
    light from the lights) the vertex gets: dark corners, darker floor at a wall's foot.
The vertices are where the faces were cut for lighting (Map.cell), so shadows and corners
are soft over a piece (2.4-3.6 m): finer pieces would pass the game's 64 KB of vertices a
room on the big rooms.

numpy does the ray tests: for a batch of rays, every drawn triangle near them
(Moller-Trumbore, vectorised).
"""
import functools
import math

try:
    import numpy as np
except ImportError:   # python -I hides a numpy installed with pip --user
    np = None


class Bake:
    def __init__(self, sun=None, sun_colour=(255, 230, 200), sun_strength=1.0, shadow_keep=0.25, ao=0.55,
                 ao_dist=160.0, ao_rays=12, ambient_gain=1.0):
        self.sun = sun                    # direction TOWARD the sun (x, y, z), None for none
        self.sun_colour = sun_colour
        self.sun_strength = sun_strength
        self.shadow_keep = shadow_keep    # how much of a light a shadowed vertex still gets
        self.ao = ao                      # 0-1: how dark a fully enclosed corner gets
        self.ao_dist = ao_dist            # units: how far around a vertex counts as "near"
        self.ao_rays = ao_rays
        self.ambient_gain = ambient_gain  # the rooms' ambient light scaled: shadows and corners take
                                          # light away, this gives some back (the report compares
                                          # the average brightness with the plain bake's)


# ---- the drawn triangles -------------------------------------------------------------

def cross(a, b):
    """np.cross for plain rows of (x, y, z): the same numbers in a third of the time."""
    ax, ay, az, bx, by, bz = a[..., 0], a[..., 1], a[..., 2], b[..., 0], b[..., 1], b[..., 2]
    return np.stack([ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx], axis=-1)


class Occluders:
    """Every drawn face as triangles (v0, edge 1, edge 2) and their bounding boxes."""

    def __init__(self, faces):
        if np is None:
            raise SystemExit("this map has a bake (Map.bake), which needs numpy: run it without -I "
                             "(python tools/maps/export.py ...), with numpy installed")
        tris = []
        for f in faces:
            if f.tex is None or f.thin:   # invisible (barriers, triggers) or a rail: light passes
                continue
            pts = f.pts
            for k in range(1, len(pts) - 1):
                tris.append((pts[0], pts[k], pts[k + 1]))
        t = np.asarray(tris, dtype=np.float64).reshape(-1, 3, 3)
        self.v0 = t[:, 0]
        self.e1 = t[:, 1] - t[:, 0]
        self.e2 = t[:, 2] - t[:, 0]
        self.lo = t.min(axis=1)
        self.hi = t.max(axis=1)

    def __len__(self):
        return len(self.v0)

    def blocked(self, orig, dirs, tmax, chunk=48):
        """For each ray (origin, unit direction, length): does it hit a drawn triangle?"""
        out = np.zeros(len(orig), dtype=bool)
        for s in range(0, len(orig), chunk):
            o = orig[s:s + chunk]
            d = dirs[s:s + chunk]
            tm = tmax[s:s + chunk]
            ends = o + d * tm[:, None]
            box_lo = np.minimum(o, ends).min(axis=0) - 1.0
            box_hi = np.maximum(o, ends).max(axis=0) + 1.0
            near = np.nonzero(np.all((self.hi >= box_lo) & (self.lo <= box_hi), axis=1))[0]
            if len(near):                # the big box may hold much that no single ray comes near
                lo, hi = np.minimum(o, ends) - 1.0, np.maximum(o, ends) + 1.0
                by_ray = np.all((self.hi[None, near] >= lo[:, None]) & (self.lo[None, near] <= hi[:, None]), axis=2)
                near = near[by_ray.any(axis=0)]
            if not len(near):
                continue
            v0, e1, e2 = self.v0[near], self.e1[near], self.e2[near]
            # Moller-Trumbore for every (ray, triangle): rays on axis 0, triangles on axis 1.
            p = cross(d[:, None, :], e2[None, :, :])
            det = np.einsum("tk,rtk->rt", e1, p)
            ok = np.abs(det) > 1e-9
            inv = np.where(ok, 1.0 / np.where(ok, det, 1.0), 0.0)
            tv = o[:, None, :] - v0[None, :, :]
            u = np.einsum("rtk,rtk->rt", tv, p) * inv
            q = cross(tv, e1[None, :, :])
            v = np.einsum("rk,rtk->rt", d, q) * inv
            t = np.einsum("tk,rtk->rt", e2, q) * inv
            hit = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1e-3) & (t < tm[:, None])
            out[s:s + chunk] = hit.any(axis=1)
        return out


# ---- the hemisphere rays -------------------------------------------------------------

@functools.lru_cache(maxsize=None)                       # a map has few different normals
def hemisphere(n, count):
    """`count` directions around the normal n (cosine-weighted, a fixed spiral), as rows."""
    n = np.asarray(n, dtype=np.float64)
    a = np.array([1.0, 0.0, 0.0]) if abs(n[0]) < 0.9 else np.array([0.0, 1.0, 0.0])
    t = np.cross(n, a)
    t /= np.linalg.norm(t)
    b = np.cross(n, t)
    out = []
    for i in range(count):
        r = math.sqrt((i + 0.5) / count)
        phi = i * 2.39996323
        x, y = r * math.cos(phi), r * math.sin(phi)
        z = math.sqrt(max(0.0, 1.0 - r * r))
        out.append(t * x + b * y + n * z)
    return np.asarray(out)


# ---- the bake ------------------------------------------------------------------------

def bake_room(bake, occ, room, near, points):
    """The colours of a room's vertices. points: [(p, n)] (p a point, n the face's normal).
    Returns [(r, g, b)] in the same order."""
    if not points:
        return []
    P = np.asarray([p for p, _ in points], dtype=np.float64)
    N = np.asarray([n for _, n in points], dtype=np.float64)
    count = len(P)
    base = P + N * 2.0          # just off the surface, so it doesn't hit its own face
    rgb = np.tile(np.asarray(room.ambient, dtype=np.float64) * bake.ambient_gain, (count, 1))

    # Corner occlusion: the share of short rays that hit something, nearer hits weighing more.
    occl = np.zeros(count)
    if bake.ao > 0 and bake.ao_rays > 0:
        orig, dirs = [], []
        for i in range(count):
            for d in hemisphere(tuple(N[i]), bake.ao_rays):
                orig.append(base[i])
                dirs.append(d)
        orig, dirs = np.asarray(orig), np.asarray(dirs)
        hits = occ.blocked(orig, dirs, np.full(len(orig), bake.ao_dist))
        occl = hits.reshape(count, bake.ao_rays).mean(axis=1)
    rgb *= (1.0 - bake.ao * occl)[:, None]
    light_scale = 1.0 - 0.5 * bake.ao * occl

    # The lights of the room and its neighbours, each with its shadow test.
    for src in near:
        for L in src.lights:
            d = np.asarray(L.pos, dtype=np.float64) - P
            dist = np.linalg.norm(d, axis=1)
            dist = np.where(dist < 1e-6, 1.0, dist)
            inside = dist < L.radius
            if not inside.any():
                continue
            fall = np.where(inside, (1.0 - np.minimum(dist / L.radius, 1.0)) ** 1.6, 0.0)
            lam = np.einsum("ik,ik->i", d, N) / dist
            lam = 0.35 + 0.65 * np.maximum(0.0, lam)
            k = fall * lam * room.lit
            idx = np.nonzero(inside)[0]
            dirs = d[idx] / dist[idx, None]
            to_light = np.linalg.norm(np.asarray(L.pos) - base[idx], axis=1)
            shadow = occ.blocked(base[idx], dirs, np.maximum(to_light - 4.0, 0.0))
            keep = np.ones(count)
            keep[idx[shadow]] = bake.shadow_keep
            k = k * keep * light_scale
            rgb += np.outer(k, np.asarray(L.colour, dtype=np.float64))

    # The sun: Lambert, and only what sees the sky that way.
    if bake.sun is not None:
        s = np.asarray(bake.sun, dtype=np.float64)
        s /= np.linalg.norm(s)
        lam = N @ s
        idx = np.nonzero(lam > 0.0)[0]
        if len(idx):
            lit = ~occ.blocked(base[idx], np.tile(s, (len(idx), 1)), np.full(len(idx), 30000.0))
            k = np.zeros(count)
            k[idx[lit]] = (lam[idx[lit]] * bake.sun_strength * room.lit)
            rgb += np.outer(k * light_scale, np.asarray(bake.sun_colour, dtype=np.float64))

    rgb = np.clip(rgb, 0, 255).astype(int)
    return [tuple(int(c) for c in row) for row in rgb]
