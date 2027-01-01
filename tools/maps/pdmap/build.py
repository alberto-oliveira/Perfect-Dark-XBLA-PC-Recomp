"""Turn a Map (geom.py) into the game's stage files.

  bg     each room: its faces cut into pieces (for vertex lighting), lit
         (baked vertex colours), given texture coordinates, and drawn by one
         display list: per texture a material block (materials.py), then
         batches of up to 16 vertices (G_VTX) and their triangles (G_TRI4).
         Plus the room table, portals (the openings) and sections 2 and 3.
  tiles  floors (walkable, flat or sloped), walls; per room.
  pads   spawn points, weapon spots, ammo crates; and the bots' waypoints
         (waypoints.py).
  setup  intro spawns, weapon spawns with ammo crates, the AI lists.

Everything is checked as it is built; problems go into the report.
"""
import math
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor

import numpy as np

from . import materials as materials_mod
from . import bake as bake_mod
from . import brushes
from .bg import BgFile, BgRoom, Portal, VBASE, G_VTX, G_COL, G_TRI4, G_ENDDL, G_TEXCMD
from .binio import Writer
from .geom import FLOOR, WALL, LADDER, BARRIER, Face
from .pads import PadsFile, Pad
from .setup import SetupWriter
from .tiles import TilesFile, Tile, FLOOR1, FLOOR2, WALL as T_WALL, BLOCK_SIGHT, BLOCK_SHOOT, STEP, DIE, LADDER as T_LADDER

PAD_HEIGHT = 63        # vanilla pads sit ~63 units above the floor
VTX_BATCH = 16         # G_VTX loads at most 16 vertices
MAX_COLOURS = 64       # a vertex's colour byte is index * 4: 64 colours per G_COL load

# The material block's commands, in vanilla order. Each texture's own values
# come from materials.json; these defaults are Felicity's common opaque ones.
MATERIAL_ORDER = ["E7", "BA001400", "B9", "FC", "BA001000", "BB", "C0", "BA001100", "BA000C00", "B7", "B6", "FB"]
MATERIAL_DEFAULTS = {
    "E7": (0xE7000000, 0x00000000),
    "BA001400": (0xBA001402, 0x00100000),
    "B9": (0xB900031D, 0x0C182078),
    "FC": (0xFC26A004, 0x1F1093FF),
    "BA001000": (0xBA001001, 0x00010000),
    "BB": (0xBB003001, 0xFFFFFFFF),
    "BA001100": (0xBA001102, 0x00000000),
    "BA000C00": (0xBA000C02, 0x00002000),
    "B7": (0xB7000000, 0x00002000),
    "FB": (0xFB000000, 0x000000FF),
}


class Report:
    def __init__(self):
        self.lines = []
        self.warnings = []

    def info(self, s): self.lines.append(s)
    def warn(self, s): self.warnings.append(s)


# ---- lighting ------------------------------------------------------------------

def light_vertex(room, rooms_near, p, n):
    """Baked colour of a vertex: the room's ambient + each nearby light, by
    distance (smooth falloff to its radius) and angle (Lambert, softened so
    faces turned away aren't black)."""
    r, g, b = room.ambient
    for src in rooms_near:
        for L in src.lights:
            d = (L.pos[0] - p[0], L.pos[1] - p[1], L.pos[2] - p[2])
            dist = math.sqrt(d[0] ** 2 + d[1] ** 2 + d[2] ** 2) or 1.0
            if dist >= L.radius:
                continue
            fall = (1.0 - dist / L.radius) ** 1.6
            lam = (d[0] * n[0] + d[1] * n[1] + d[2] * n[2]) / dist
            lam = 0.35 + 0.65 * max(0.0, lam)
            k = fall * lam * room.lit
            r += L.colour[0] * k
            g += L.colour[1] * k
            b += L.colour[2] * k
    return (min(255, int(r)), min(255, int(g)), min(255, int(b)))


def quantise(colours, limit=MAX_COLOURS):
    """The `limit` colours that serve a room best: {colour: the one to use for it}.
    colours: {colour: how many corners have it}. They are divided in groups: first the
    widest group is halved until there are enough, then every colour moves to the group
    whose average is nearest, a few times over (k-means). Simply rounding them, as this did
    before, turned warm greys into pink and green patches."""
    if len(colours) <= limit:
        return {c: c for c in colours}
    every = list(colours)
    C, W = np.array(every, float), np.sqrt(np.array([colours[c] for c in every], float))
    groups = [np.arange(len(every))]
    while len(groups) < limit:
        spread = [np.ptp(C[g], axis=0).max() * math.sqrt(W[g].sum()) if len(g) > 1 else 0.0 for g in groups]
        g = groups.pop(int(np.argmax(spread)))
        g = g[np.argsort(C[g][:, np.ptp(C[g], axis=0).argmax()], kind="stable")]
        groups += [g[:len(g) // 2], g[len(g) // 2:]]
    mean = np.array([np.average(C[g], axis=0, weights=W[g]) for g in groups])
    for _ in range(8):
        near = ((C[:, None] - mean[None]) ** 2).sum(2).argmin(1)
        for k in set(near.tolist()):
            mean[k] = np.average(C[near == k], axis=0, weights=W[near == k])
    mean = np.round(mean).astype(int).tolist()
    return {c: tuple(mean[k]) for c, k in zip(every, near.tolist())}


# ---- texture coordinates -----------------------------------------------------

def uv_axes(normal):
    """Which world axes a face's texture follows: floors/ceilings x and z;
    walls their horizontal axis and -y (so textures stand upright)."""
    ax = max(range(3), key=lambda i: abs(normal[i]))
    if ax == 1:
        return (0, 1.0), (2, 1.0)
    return ((2, 1.0) if ax == 0 else (0, 1.0)), (1, -1.0)


# ---- pieces ------------------------------------------------------------------------

def pieces(face, cell):
    return split(face.pts, cell)


def split(pts, cell):
    """Cut a face into smaller polygons, so that the light can change across it (quads: a
    grid; others: halved along the map's axes until they are small enough)."""
    if len(pts) != 4:
        size = [max(p[k] for p in pts) - min(p[k] for p in pts) for k in range(3)]
        axis = size.index(max(size))
        if size[axis] <= cell:
            return [pts]
        plane = tuple(1.0 if k == axis else 0.0 for k in range(3))
        halves = brushes.cut(pts, plane, min(p[axis] for p in pts) + size[axis] / 2)
        return [q for half in halves if half for q in split(half, cell)]
    a, b, c, d = pts
    lu = max(math.dist(a, b), math.dist(d, c))
    lv = max(math.dist(a, d), math.dist(b, c))
    nu, nv = max(1, math.ceil(lu / cell)), max(1, math.ceil(lv / cell))

    def at(u, v):
        top = [a[k] + (b[k] - a[k]) * u for k in range(3)]
        bot = [d[k] + (c[k] - d[k]) * u for k in range(3)]
        return tuple(top[k] + (bot[k] - top[k]) * v for k in range(3))
    out = []
    for i in range(nu):
        for j in range(nv):
            out.append([at(i / nu, j / nv), at((i + 1) / nu, j / nv), at((i + 1) / nu, (j + 1) / nv),
                        at(i / nu, (j + 1) / nv)])
    return out


# The game draws at most 50,000 triangle corners in a frame (sub_8226BA00). Past that it writes
# beyond its buffer and complains once for every triangle ("tw/td trap hit (type 22)" in the log),
# which alone pulls it down to 7 fps.
MOST_TRIANGLES = 50000 // 3
EVEN = 14               # of 255: a light this close to a straight run from corner to corner needs no cut


def lit_pieces(pts, cell, light, most, even=EVEN):
    """The pieces of split(), but cut only where the light needs it: an evenly lit wall stays one
    piece. light: a corner -> its colour.
    most: no piece longer than this (a texture coordinate has 16 bits). Saves about a third of the triangles, of which the game
    draws at most MOST_TRIANGLES in a frame."""
    fine = split(pts, cell)
    if len(fine) == 1:
        return fine
    off = lambda a, b: max(abs(x - y) for x, y in zip(a, b))
    if len(pts) != 4:
        cols = [light(p) for q in fine for p in q]
        small = all(math.dist(p, q) <= most for p in pts for q in pts)
        return [pts] if small and all(max(c[k] for c in cols) - min(c[k] for c in cols) <= even for k in range(3)) else fine
    # split() made a grid, row by row: find the coarsest one that shows the same light
    a, b, c, d = pts
    wide, high = max(math.dist(a, b), math.dist(d, c)), max(math.dist(a, d), math.dist(b, c))
    nu = max(1, math.ceil(wide / cell))
    nv = len(fine) // nu
    col = {}                                     # the light at each crossing of the fine grid
    for k, q in enumerate(fine):
        i, j = divmod(k, nv)
        for p, at in zip(q, ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))):
            col[at] = light(p)

    def shows_same(mu, mv):
        su, sv = nu // mu, nv // mv
        if wide / mu > most or high / mv > most:
            return (mu, mv) == (nu, nv)
        for (i, j), c in col.items():
            i0, j0 = min(i // su, mu - 1) * su, min(j // sv, mv - 1) * sv
            u, v = (i - i0) / su, (j - j0) / sv
            four = (col[i0, j0], col[i0 + su, j0], col[i0 + su, j0 + sv], col[i0, j0 + sv])
            # as the game draws it: two triangles, (0, 1, 2) and (0, 2, 3)
            w = (1 - u, u - v, v, 0) if u >= v else (1 - v, 0, u, v - u)
            if off(c, [sum(f * k[n] for f, k in zip(w, four)) for n in range(3)]) > even:
                return False
        return True
    grids = [(mu, mv) for mu in range(1, nu + 1) if nu % mu == 0 for mv in range(1, nv + 1) if nv % mv == 0]
    for mu, mv in sorted(grids, key=lambda g: g[0] * g[1]):
        if shows_same(mu, mv):
            break
    su, sv = nu // mu, nv // mv
    return [(fine[i * su * nv + j * sv][0], fine[(i * su + su - 1) * nv + j * sv][1],
             fine[(i * su + su - 1) * nv + j * sv + sv - 1][2], fine[i * su * nv + j * sv + sv - 1][3])
            for i in range(mu) for j in range(mv)]


def real(pts):
    """A polygon as the files hold it, in whole cm, each corner once; None if nothing is left
    of it. A cut can leave slivers that round to a line: the game divides by the size of a
    collision polygon, and by zero for those (hundreds of times a frame on the Tower)."""
    pts = [tuple(round(c) for c in p) for p in pts]
    pts = [p for i, p in enumerate(pts) if p != pts[i - 1]]
    return pts if len(pts) > 2 and brushes.area(pts) >= 1 else None


# ---- the room display list ---------------------------------------------------

# PD's texture command (C0) carries each direction's mode in its first word: s in
# bits 22-23, t in bits 20-21: 0 wraps, 1 clamps (the vanilla bands and Skedar
# tiles, mapped once per face there), 2 mirrors.
C0_S_SHIFT, C0_T_SHIFT, C0_CLAMP, C0_MIRROR = 22, 20, 1, 2


def unclamp(w0):
    """The C0 first word with each clamped direction made to wrap."""
    for shift in (C0_S_SHIFT, C0_T_SHIFT):
        if (w0 >> shift) & 3 == C0_CLAMP:
            w0 &= ~(3 << shift)
    return w0


def material_cmds(tex, mats, wrap=False):
    m = mats.get(tex)
    state = dict(MATERIAL_DEFAULTS)
    c0 = (0xC0080002, 0)
    if m:
        for k, v in m["state"].items():
            state[k] = tuple(v)
        c0 = tuple(m["c0"])
        if "B6" in m["state"]:
            state.pop("B7", None)
    cmds = []
    for k in MATERIAL_ORDER:
        if k == "C0":
            w0 = unclamp(c0[0]) if wrap else c0[0]
            cmds.append((w0, (c0[1] & ~0xFFF) | tex))
        elif k in state:
            cmds.append(state[k])
    return cmds


# The render mode's low half (the B9 command's second word) of a see-through surface:
# a plain one, and an overlay laid on the surface behind it (a graffiti, a stain).
XLU_MODES = (0x49D8, 0x4DD8)


def is_xlu(tex, mats):
    """Does the game blend this texture over what's behind it? All of the vanilla arenas'
    see-through surfaces sit in the rooms' second list, drawn after every opaque one."""
    return tex in mats and mats[tex]["state"].get("B9", (0, 0))[1] & 0xFFFF in XLU_MODES


def is_cut(tex, mats):
    """An opaque texture with holes: each pixel is drawn or not (render mode bit CVG_X_ALPHA)."""
    return tex in mats and not is_xlu(tex, mats) and bool(mats[tex]["state"].get("B9", (0, 0))[1] & 0x1000)


def mirrored(tex, mats):
    """(s, t): is the texture drawn mirrored on every other repeat?"""
    w0 = mats[tex]["c0"][0] if tex in mats else 0
    return (w0 >> C0_S_SHIFT) & 3 == C0_MIRROR, (w0 >> C0_T_SHIFT) & 3 == C0_MIRROR


def build_room_gfx(base, batches_by_tex, mats, wrap=()):
    """The room's vertices and its two display lists: the opaque one, and the
    see-through one (None without see-through surfaces).

    batches_by_tex: {tex: [(verts, tris)]}; verts = [(x, y, z, s, t, colour index)],
    tris = [(i, j, k)] indices into verts (< 16)."""
    verts = []
    opaque, xlu = [], []
    for tex, batches in batches_by_tex.items():
        dl = xlu if is_xlu(tex, mats) else opaque
        dl.extend(material_cmds(tex, mats, tex in wrap))
        dl.append((G_COL << 24, 0x0D000000))   # all the room's colours (as vanilla)
        for bverts, btris in batches:
            first = len(verts)
            verts.extend(bverts)
            n = len(bverts)
            dl.append(((G_VTX << 24) | (((n - 1) << 4) << 16) | (n * 12), 0x0E000000 + first * 12))
            for k in range(0, len(btris), 4):
                group = btris[k:k + 4]
                w0, w1 = G_TRI4 << 24, 0
                for t, (x, y, z) in enumerate(group):
                    w1 |= (x & 0xF) << (t * 8) | (y & 0xF) << (t * 8 + 4)
                    w0 |= (z & 0xF) << (t * 4)
                dl.append((w0, w1))
    for dl in (opaque, xlu):
        dl.append((G_ENDDL << 24, 0))
    return verts, opaque, xlu if len(xlu) > 1 else None


def room_bytes(base, verts, colours, opaque, xlu=None):
    """Room gfx block bytes (layout as vanilla: header, a leaf block per display list,
    pad, empty display list, vertices, colours, the display lists). The lists share the
    vertices and colours, as in Pipes' rooms."""
    dls = [opaque] + ([xlu] if xlu else [])
    w = Writer()
    w.raw(bytes(0x18))
    leaves = []                        # from 0x18: one leaf block per display list
    for _ in dls:
        leaves.append(w.tell())
        w.raw(bytes(0x14))
    w.pad_to(8)
    w.u32(G_ENDDL << 24); w.u32(0)    # the empty display list vanilla rooms have
    vtx = w.tell()
    for (x, y, z, s, t, ci) in verts:
        w.s16(x); w.s16(y); w.s16(z); w.u8(0); w.u8(ci * 4); w.s16(s); w.s16(t)
    w.pad_to(8)
    col = w.tell()
    for (r, g, b) in colours:
        w.u32((r << 24) | (g << 16) | (b << 8) | 0xFF)
    w.pad_to(8)
    gdls = []
    for dl in dls:
        gdls.append(w.tell())
        for w0, w1 in dl:
            w.u32(w0); w.u32(w1)
    w.put_u32(0x00, base + vtx)
    w.put_u32(0x04, base + col)
    w.put_u32(0x08, base + leaves[0])  # opaque blocks
    w.put_u32(0x0C, base + leaves[1] if xlu else 0)   # see-through blocks
    w.put_u16(0x10, 0xFFFF)            # lights index -1
    w.put_u16(0x12, 0)
    for leaf, gdl in zip(leaves, gdls):
        w.put_u32(leaf + 4, 0)         # leaf: type 0, next none
        w.put_u32(leaf + 8, base + gdl)
        w.put_u32(leaf + 12, base + vtx)
        w.put_u32(leaf + 16, base + col)
    return w.bytes()


# ---- the whole map ---------------------------------------------------------------

def _add_light_padding(m):
    """Empty rooms at the end of the room list, far away from the map, with no
    openings, so the game's light transfer table fits (docs/research/stage-files.md,
    "Light transfer padding").

    At load the game (lights_reset_2) packs each room's row of the room-to-room light
    transfer table (how much light each room passes to each other room) into a scratch
    buffer with one row of g_NumRooms bytes per room. The packing (func0f177a54) takes
    a byte per non-zero entry, 2 per run of zeros, and 2 to end, so a row with many
    neighbours, mixed with rooms it doesn't reach, takes more than g_NumRooms bytes. It
    runs into the next row, which is packed next and overwrites its end: that room's
    list then names rooms that don't exist. A shot's muzzle flash marks the listed rooms
    (g_Rooms[n].flags |= BRIGHTNESS_DIRTY_TEMP), and with a room past the end the write
    lands in the rooms' portal lists after g_Rooms: later the portal traversal reads a
    portal that doesn't exist and the game crashes (the Tower, 31 rooms all open to each
    other, 2026-12-16). Vanilla maps' rows are mostly zeros and fit.

    The worst row takes about 1.5 bytes per room. Padding rooms make every row longer
    but cost nothing to pack (a row's zeros at the end aren't stored), so with half as
    many padding rooms as real ones (+4) every row fits."""
    real = list(m.rooms)
    first = real[0]
    for k in range(len(real) // 2 + 4):
        # 40-unit boxes in a line 20000 below the map: nobody gets there, and they
        # touch nothing (rooms are joined only by openings, made explicitly).
        x = -16000 + k * 200
        r = m.room(f"light-pad-{k + 1}", (x, -20000, 16000), (x + 40, -19960, 16040),
                   floor=first.floor_tex, wall=first.wall_tex, ceiling=first.wall_tex)
        r.padding = True


def build(m, report=None, mats=None, paths=True):
    """Returns (files, report, extra). paths=False leaves out the bots' waypoints (slow on a
    big map): only for a quick look in the viewer."""
    report = report or Report()
    mats = mats if mats is not None else materials_mod.load()
    _add_light_padding(m)
    faces = m.faces()
    rooms = m.rooms
    nrooms = len(rooms)

    neighbours = defaultdict(set)
    for op in m.openings:
        neighbours[op.a.index].add(op.b)
        neighbours[op.b.index].add(op.a)

    # Room positions: the centre of each room's box.
    pos = {r.index: tuple(round((r.lo[k] + r.hi[k]) / 2) for k in range(3)) for r in rooms}

    # ---- the bake (Map.bake): every room's vertex colours at once, with ray tests ----
    baked = {}   # (room index, point, normal) -> colour
    if m.bake is not None:
        occ = bake_mod.Occluders(faces)
        plain_sum = baked_sum = 0
        jobs = []
        for r in rooms:
            near = [r] + sorted(neighbours[r.index], key=lambda x: x.index)
            keys = []
            for f in faces:
                if f.room is r and f.tex is not None:
                    for poly in pieces(f, r.cell or m.cell):
                        keys.extend((tuple(p), tuple(f.normal)) for p in poly)
            keys = list(dict.fromkeys(keys))
            jobs.append((r, near, keys))
        # Several rooms at once: nearly all the time goes into numpy, which lets threads run together.
        with ThreadPoolExecutor(4) as pool:
            baked_rooms = list(pool.map(lambda j: bake_mod.bake_room(m.bake, occ, *j), jobs))
        for (r, near, keys), cols in zip(jobs, baked_rooms):
            for k, c in zip(keys, cols):
                baked[(r.index,) + k] = c
            # The plain bake's colours, to compare the brightness.
            plain_sum += sum(sum(light_vertex(r, near, p, n)) for p, n in keys)
            baked_sum += sum(sum(c) for c in cols)
        report.info(f"bake: {len(baked)} vertices, {len(occ)} occluding triangles, sun {m.bake.sun}, "
                    f"ao {m.bake.ao} over {m.bake.ao_dist} units, shadows keep {m.bake.shadow_keep}, "
                    f"ambient x{m.bake.ambient_gain}; average brightness {baked_sum / max(1, len(baked)) / 3:.1f} "
                    f"(plain bake {plain_sum / max(1, len(baked)) / 3:.1f})")

    # ---- render data per room ----
    room_data = {}
    textures_used = set()
    for r in rooms:
        near = [r] + sorted(neighbours[r.index], key=lambda x: x.index)
        tris_by_tex = defaultdict(list)   # tex -> [((p, s, t, col) x3)]
        raw_cols = Counter()
        px, py, pz = pos[r.index]
        for f in faces:
            if f.room is not r or f.tex is None:
                continue
            if f.tex not in mats:
                report.warn(f"room {r.name}: texture 0x{f.tex:X} is not in materials.json (drawn with defaults)")
            n64w, n64h = (mats[f.tex]["n64"] if f.tex in mats else (32, 32)) or (32, 32)
            (ua, us), (va, vs) = uv_axes(f.normal)
            textures_used.add(f.tex)
            glows = f.tex in m.glow                       # it shines: no light falls on it
            if baked and m.even_light:
                # 1024 texels fit; up to two repeats of the texture go to the shift below
                scale = max(math.hypot(*a[:3]) for a in f.texmap) if f.texmap else m.density * max(abs(us), abs(vs)) * 2
                cut = lit_pieces(f.pts, r.cell or m.cell, lambda p: (255, 255, 255) if glows else baked[(r.index, tuple(p), tuple(f.normal))], 860 / scale,
                                 EVEN * 3 if f.detail else EVEN)          # (trims are small)
            else:
                cut = pieces(f, r.cell or m.cell)
            for poly in cut:
                vs_ = []
                for p in poly:
                    col = (255, 255, 255) if glows else baked[(r.index, tuple(p), tuple(f.normal))] if baked else light_vertex(r, near, p, f.normal)
                    raw_cols[col] += 1
                    if f.texmap:  # placed in an editor: texels = the point along each axis + an offset
                        s, t = (32 * (p[0] * a[0] + p[1] * a[1] + p[2] * a[2] + a[3]) for a in f.texmap)
                    elif f.uv:    # mapped on its own (a ladder)
                        dens, o = f.uv
                        s = (p[ua] - o[ua]) * us * dens * 32
                        t = (p[va] - o[va]) * vs * dens * 32
                    else:
                        s = p[ua] * us * m.density * 32
                        t = p[va] * vs * m.density * 32
                    vs_.append([p, s, t, col])
                # Shift s and t by whole texture repeats to keep them small. A mirrored
                # texture looks the same again only after TWO repeats: shifted by one, this
                # piece showed the picture flipped next to its neighbours.
                mirror_s, mirror_t = mirrored(f.tex, mats)
                rep_s, rep_t = n64w * 32 * (1 + mirror_s), n64h * 32 * (1 + mirror_t)
                # (+ 0.5: a clamped texture fitted to its face starts at exactly 0)
                ds = math.floor((min(v[1] for v in vs_) + 0.5) / rep_s) * rep_s
                dt = math.floor((min(v[2] for v in vs_) + 0.5) / rep_t) * rep_t
                for v in vs_:
                    v[1] -= ds
                    v[2] -= dt
                for k in range(1, len(vs_) - 1):   # fan into triangles
                    tris_by_tex[f.tex].append((vs_[0], vs_[k], vs_[k + 1]))
        q = quantise(raw_cols)
        palette = sorted(set(q.values()))
        index = {c: i for i, c in enumerate(palette)}

        # Batch the triangles: up to 16 distinct vertices per G_VTX.
        batches_by_tex = {}
        nverts = ntris = 0
        for tex, tris in tris_by_tex.items():
            batches = []
            bverts, bmap, btris = [], {}, []
            for tri in tris:
                keys = []
                for (p, s, t, col) in tri:
                    key = (round(p[0] - px), round(p[1] - py), round(p[2] - pz), round(s), round(t),
                           index[q[col]])
                    keys.append(key)
                if not real([k[:3] for k in keys]):
                    continue
                new = [k for k in dict.fromkeys(keys) if k not in bmap]
                if len(bverts) + len(new) > VTX_BATCH:
                    batches.append((bverts, btris))
                    bverts, bmap, btris = [], {}, []
                    new = list(dict.fromkeys(keys))
                for k in new:
                    bmap[k] = len(bverts)
                    bverts.append(k)
                btris.append(tuple(bmap[k] for k in keys))
            if bverts:
                batches.append((bverts, btris))
            batches_by_tex[tex] = batches
            nverts += sum(len(b[0]) for b in batches)
            ntris += len(tris)
        for (x, y, z, s, t, ci) in [v for bs in batches_by_tex.values() for b in bs for v in b[0]]:
            if not all(-32768 <= c <= 32767 for c in (x, y, z, s, t)):
                report.warn(f"room {r.name}: a vertex is out of s16 range ({x}, {y}, {z}, {s}, {t})")
                break
        # The game draws garbage (stretched, untextured triangles) from a room
        # whose vertices pass 64 KB (12 bytes each, so 5461 of them): the later
        # ones wrap back to the start (found on Spires, 2026-12-04). Fewer, larger
        # lighting pieces (Map(cell=...)) or a split room bring it back under.
        if nverts * 12 > 0xFFFF:
            report.warn(f"room {r.name}: {nverts} vertices ({nverts * 12} B) pass the game's 64 KB a room: "
                        f"it draws garbage; raise Map(cell=...) (now {m.cell}) or split the room")
        room_data[r.index] = (batches_by_tex, palette, nverts, ntris)

    total = sum(d[3] for d in room_data.values())
    report.info(f"{total} triangles in all; the game draws at most {MOST_TRIANGLES} in a frame")
    # With everything in view (open maps come close) the players, guns and effects need their share too.
    if total > MOST_TRIANGLES * 0.93:
        report.warn(f"{total} triangles: seen all at once they'd leave too little of the game's {MOST_TRIANGLES} a frame "
                    f"for the players and effects; raise pd_cell or use simpler shapes")

    # ---- the bg file ----
    bg = BgFile()
    bg.header_words = [0, 0, 0, 1, 1, 0]          # bg commands and lights present (as vanilla)
    bg.cmds_raw = bytes.fromhex("0001000000000000")
    bg.lights_raw = b""
    bg.rooms = [BgRoom(0, (0.0, 0.0, 0.0), 0, 0)]
    for r in rooms:
        bg.rooms.append(BgRoom(1, tuple(float(c) for c in pos[r.index]), 128, 255))
    bg.rooms.append(BgRoom(1, (0.0, 0.0, 0.0), 0, 0))   # end sentinel
    bg.rooms.append(BgRoom(0, (0.0, 0.0, 0.0), 0, 0))
    # Portals: one per opening (vertex group = the opening's 4 corners).
    bg.portals, bg.portal_groups = [], []
    for i, op in enumerate(m.openings):
        pt = Portal()
        pt.vindex = i + 1
        pt.room1, pt.room2 = op.a.index, op.b.index
        pt.flags = 0
        pt.pad = b"\0"
        pt.vertices = [tuple(float(c) for c in p) for p in op.polygon()]
        bg.portals.append(pt)
        bg.portal_groups.append((4, b"\0\0\0", pt.vertices))
    bg.portal_groups.append((0, b"\0\0\0", []))
    bg.textures = sorted(textures_used)
    bg.tail = b""

    # Room bytes need their virtual address, which depends on the primary
    # data's size: write once to learn it, then again with the right bases.
    room_bytes_by_index = {r.index: b"" for r in rooms}
    for _ in range(2):
        base = VBASE + _primary_size(bg, nrooms)
        for r in rooms:
            batches_by_tex, palette, _, _ = room_data[r.index]
            verts, opaque, xlu = build_room_gfx(base, batches_by_tex, mats, m.tex_wrap)
            data = room_bytes(base, verts, palette, opaque, xlu)
            room_bytes_by_index[r.index] = data
            base += len(data)
    for r in rooms:
        data = room_bytes_by_index[r.index]
        # The box of everything the room draws: its own box, plus the tunnels
        # through walls it owns (they reach past it).
        lo_, hi_ = list(r.lo), list(r.hi)
        for f in faces:
            if f.room is r:
                for p in f.pts:
                    for k in range(3):
                        lo_[k], hi_[k] = min(lo_[k], p[k]), max(hi_[k], p[k])
        bb = tuple(lo_[k] - pos[r.index][k] for k in range(3)) + tuple(hi_[k] - pos[r.index][k] for k in range(3))
        bg.bboxes[r.index] = tuple(int(c) for c in bb)
        ntex = len(room_data[r.index][0])
        # The engine allocates this * 16 (+ 0x100) for the room: the data plus
        # the texture commands' expansion (tex_load_from_gdl adds GBI for each
        # texture). Generous, like vanilla's (2-4x the room's size).
        bg.allocs[r.index] = min(0xFFFF, (len(data) * 2 + ntex * 0x200 + 0x800 + 15) // 16)
        bg.nlights[r.index] = 0
        _, palette, nv, nt = room_data[r.index]
        report.info(f"room {r.index:2d} {r.name:14s} {nt:5d} tris {nv:5d} verts {len(palette):3d} colours "
                    f"{ntex:2d} textures {len(data):6d} B")
    bg_bytes = bg.write(room_bytes=room_bytes_by_index)

    # ---- tiles ----
    tiles = TilesFile()
    tiles.rooms = [[] for _ in range(nrooms + 1)]
    for f in faces:
        if f.collide is None:
            continue
        pts = real(f.pts)
        if not pts:
            continue
        if f.collide == FLOOR:
            flags = FLOOR1 | FLOOR2 | BLOCK_SIGHT | BLOCK_SHOOT
            if f.step:
                flags |= STEP
            if f.die:
                flags |= DIE
            # vanilla floors run clockwise seen from above (negative shoelace in x, z)
            area = sum(pts[i][0] * pts[(i + 1) % len(pts)][2] - pts[(i + 1) % len(pts)][0] * pts[i][2]
                       for i in range(len(pts)))
            if area > 0:
                pts = list(reversed(pts))
        elif f.collide == BARRIER:
            # an open side: stops people (WALL) but neither sight nor shots, so
            # bullets fly out into the sky instead of sparking in mid-air
            flags = T_WALL
        else:
            flags = T_WALL | BLOCK_SIGHT | BLOCK_SHOOT
            if f.collide == LADDER:
                flags |= T_LADDER | FLOOR2      # 0x5E, as Warehouse's ladder
            # walls: top, bottom, bottom, top (vanilla order) for quads
            if len(pts) == 4:
                ys = sorted({p[1] for p in pts})
                tops = [p for p in pts if p[1] == ys[-1]]
                bots = [p for p in pts if p[1] == ys[0]]
                if len(tops) == 2 and len(bots) == 2:
                    a, b = tops
                    # the corner under each top one (a turned wall's may be 1 off, by the rounding)
                    under = lambda t: next((p for p in bots if abs(p[0] - t[0]) <= 1 and abs(p[2] - t[2]) <= 1), None)
                    if under(a) and under(b) and under(a) != under(b):
                        pts = [a, (a[0], ys[0], a[2]), (b[0], ys[0], b[2]), b]
        t = Tile(pts, flags, f.floortype if f.collide == FLOOR else 0, 0x333 if f.collide == FLOOR else 0x111)
        tiles.rooms[f.room.index].append(t)
    tiles_bytes = tiles.write()

    # ---- pads ----
    pads = PadsFile()
    spawn_pads = []
    for p, facing in m.spawns:
        a = math.radians(facing)
        look = (round(math.sin(a), 4), 0.0, round(math.cos(a), 4))
        spawn_pads.append(len(pads.pads))
        pads.pads.append(Pad(pos=(int(p[0]), int(p[1]) + PAD_HEIGHT, int(p[2])), look=look))
    weapon_pads = []        # (weapon pad, crate pad or None)
    for p, crate in m.weapons:
        wp = len(pads.pads)
        pads.pads.append(Pad(pos=(int(p[0]), int(p[1]) + PAD_HEIGHT, int(p[2]))))
        cp = None
        if crate is not None:
            cp = len(pads.pads)
            pads.pads.append(Pad(pos=(int(crate[0]), int(crate[1]) + PAD_HEIGHT, int(crate[2]))))
        weapon_pads.append((wp, cp))
    # ---- engine mechanics: doors, glass, lasers, lifts (objects.py) ----
    from . import objects
    object_cmds = b""
    glass_floors = []   # walkable glass: floors for the bots' waypoints only (no tiles)
    glass_strips = []   # the same for turned panes: their corners

    def glass_floor_room(pad):
        # A glass floor's pad gets its room from us, the room of the level it lies in.
        # Found at load, a pane lying just over a level boundary (the Tower's rings,
        # 20 over a level's floor) could get the room BELOW it: the game then
        # registers the pane only in that level's rooms (obj_find_rooms floods from it
        # through portals its flat box touches, so never back up), and a player
        # standing on it, in the rooms above, isn't held by it and falls through.
        r = _room_at(m, (pad.pos[0], pad.pos[1] + 10, pad.pos[2]))
        if r is not None:
            pad.room = r.index
        return pad
    for kind, a in m.objects:
        if kind == "glass_pane":
            lo, hi = a["lo"], a["hi"]
            pn = len(pads.pads)
            if a["flat"]:
                pads.pads.append(glass_floor_room(objects.glass_floor_pad(lo, hi)))
                object_cmds += objects.glass_floor(pn, a.get("unbreakable", False))
                if a["walkable"]:
                    glass_floors.append((min(lo[0], hi[0]), lo[1], min(lo[2], hi[2]),
                                         max(lo[0], hi[0]), max(lo[2], hi[2])))
            else:
                axis = 0 if lo[0] == hi[0] else 2       # the pane's plane: x = const or z = const
                other = 2 if axis == 0 else 0
                pads.pads.append(objects.wall_pad(axis, lo[axis], (lo[other] + hi[other]) / 2, lo[1],
                                                  abs(hi[other] - lo[other]), hi[1] - lo[1], 0, "glass"))
                object_cmds += objects.glass(pn, a.get("unbreakable", False))
            continue
        if kind == "glass_strip":
            pn = len(pads.pads)
            pads.pads.append(glass_floor_room(objects.glass_strip_pad(a["centre"], a["y"], a["length"], a["width"], a["dir"])))
            object_cmds += objects.glass_floor(pn, a["unbreakable"])
            if a["walkable"]:
                glass_strips.append(([(x, a["y"], z) for x, z in
                                      m.strip_corners(a["centre"], a["length"], a["width"], a["dir"])]))
            continue
        if kind == "glass_flat":
            # pad: up (its y, the pane's thickness) = the sky, look (its z, the
            # pane's depth) = +z, so its x (up x look) = +x is the pane's width
            (x0, y, z0), (x1, _, z1) = a["lo"], a["hi"]
            pn = len(pads.pads)
            pads.pads.append(Pad(pos=(int((x0 + x1) / 2), int(y), int(z0)), up=(0.0, 1.0, 0.0), look=(0.0, 0.0, 1.0),
                                 bbox=(-(x1 - x0) / 2, (x1 - x0) / 2, 0.0, 0.0, 0.0, float(z1 - z0))))
            object_cmds += objects.glass(pn)
            continue
        op = a["opening"]
        axis, coord, rect = op.axis, op.coord, op.rect
        # the doorway's span along the wall and its height (rect is in the
        # plane's other two axes, in x, y, z order)
        if axis == 0:
            (y0, w0, y1, w1) = rect
        else:
            (w0, y0, w1, y1) = rect
        centre, width, height = (w0 + w1) / 2, w1 - w0, y1 - y0
        if kind == "door_a52":
            pn = len(pads.pads)
            # on the portal's face: the pad must lie in a room (in the wall's
            # middle the door wasn't drawn from one side). Map.door frames it.
            pads.pads.extend(objects.a52_door_pads(axis, coord, centre, y0, width, height))
            object_cmds += objects.a52_door(pn, pn + 1)
        elif kind == "door":
            pn = len(pads.pads)
            pads.pads.append(objects.wall_pad(axis, coord, centre, y0, width, height, 20, "door"))
            object_cmds += objects.door(pn, automatic=a.get("automatic", True), sticky=a.get("rusty", False))
        elif kind == "glass":
            pn = len(pads.pads)
            pads.pads.append(objects.wall_pad(axis, coord, centre, y0, width, height, 0, "glass"))
            object_cmds += objects.glass(pn, a.get("unbreakable", False))
        elif kind == "laser":
            n = a["beams"]
            for k in range(n):
                pn = len(pads.pads)
                yb = y0 + 25 + (height - 70) * k / max(1, n - 1)
                pads.pads.append(objects.wall_pad(axis, coord, centre, yb, width, 30, 8, "laser"))
                object_cmds += objects.laser(pn)
    fixed = []          # (pad, links to other fixed indices, link to the floor's waypoints)
    exclude = []        # (x0, z0, x1, z1, y0, y1): no generated waypoints there
    lift_activations = []
    for n, L in enumerate(m.lifts, start=1):
        ys = [st[1] for st in L["stops"]]
        stops = []
        if L.get("kind") == "elevator":
            # Grid's elevator: the cab's pad per stop, then each stop's door halves
            door_pads = []
            for (sx, sy, sz) in L["stops"]:
                stops.append(len(pads.pads))
                pads.pads.append(objects.cab_pad(sx, sy, sz, L["axis"]))
            for (sx, sy, sz), sign in zip(L["stops"], L["sides"]):
                pair = []
                for pad in objects.lift_door_pads(sx, sy, sz, L["axis"], sign, L["plane"]):
                    pair.append(len(pads.pads))
                    pads.pads.append(pad)
                door_pads.append(tuple(pair))
            object_cmds += objects.elevator(n, stops, door_pads, L.get("speed", 1.0))
        else:
            for (sx, sy, sz) in L["stops"]:
                stops.append(len(pads.pads))
                pads.pads.append(objects.lift_pad(sx, sy, sz, *L.get("half", (objects.LIFT_HALF_X, objects.LIFT_HALF_Z))))
            object_cmds += objects.lift(n, stops)
        lift_activations.append((n, n))
        # The bots' pads, as Ravine's 3-stop lift: the ON pads (one per stop)
        # all linked to each other; each WAIT pad (one or more a stop) linked to
        # its own ON pad and to the floor around it. In `fixed`, each stop's
        # WAIT pads come first, then its ON pad: on_at[k] is stop k's ON pad.
        stop_pads = objects.lift_ai_pads(n, L["stops"], L["waits"])
        on_at, at = [], len(fixed)
        for waits_k, on in stop_pads:
            at += len(waits_k)
            on_at.append(at)
            at += 1
        for k, (waits_k, on) in enumerate(stop_pads):
            for wait in waits_k:
                fixed.append((wait, [on_at[k]], True, []))
            fixed.append((on, [on_at[j] for j in range(len(stop_pads)) if j != k], False, []))
        x0, z0, x1, z1 = L["exclude"]
        exclude.append((x0 - 40, z0 - 40, x1 + 40, z1 + 40, min(ys) - 10, max(ys) + 10))

    # Ladders: a waypoint at the foot and one where you step off at the top,
    # linked both ways (as Warehouse's ladder), each joined to its floor.
    for L in m.ladders:
        (bx, by, bz), (tx, ty, tz) = L["bottom"], L["top"]
        base = len(fixed)
        fixed.append((Pad(pos=(int(bx), int(by) + 50, int(bz))), [base + 1], True, []))
        fixed.append((Pad(pos=(int(tx), int(ty) + 50, int(tz))), [base], True, []))

    # Teleporters: a waypoint on the pad and one at the destination, linked ONE
    # way (pad -> destination), each also joined to its floor's waypoints.
    for t in m.teleports:
        (x, y, z), (tx, ty, tz) = t["pos"], t["dest"]
        base = len(fixed)
        fixed.append((Pad(pos=(int(x), int(y) + 50, int(z))), [], True, [base + 1]))
        fixed.append((Pad(pos=(int(tx), int(ty) + 50, int(tz))), [], True, []))

    # Drops: a waypoint at the upper floor's edge and one on the floor below,
    # linked ONE way (down), each joined to its floor's waypoints.
    for d in m.drops:
        (x, y, z), (tx, ty, tz) = d["frm"], d["to"]
        base = len(fixed)
        fixed.append((Pad(pos=(int(x), int(y) + 50, int(z))), [], True, [base + 1]))
        fixed.append((Pad(pos=(int(tx), int(ty) + 50, int(tz))), [], True, []))

    exclude += m.keep_off
    from . import waypoints
    # No waypoints on a glazed window's sill (the floor of its tunnel through the
    # wall): the bots would walk into the glass to reach them.
    for kind, a in m.objects:
        if kind == "glass":
            op = a["opening"]
            lo_a, hi_a = sorted((op.near, op.coord))
            if op.axis == 0:                       # rect = (y0, z0, y1, z1)
                y0, z0, y1, z1 = op.rect
                exclude.append((lo_a - 1, z0 - 1, hi_a + 1, z1 + 1, y0 - 10, y1))
            elif op.axis == 2:                     # rect = (x0, y0, x1, y1)
                x0, y0, x1, y1 = op.rect
                exclude.append((x0 - 1, lo_a - 1, x1 + 1, hi_a + 1, y0 - 10, y1))
    # Walls the bots can't cross that are objects, not tiles: laser gates, glazed
    # windows, and free-standing upright glass (railings): the waypoints would
    # otherwise link straight through them, and the bots press into the glass.
    blockers = [a["opening"].polygon() for kind, a in m.objects if kind in ("laser", "glass")]
    for kind, a in m.objects:
        if kind == "glass_pane" and not a["flat"]:
            (x0, y0, z0), (x1, y1, z1) = a["lo"], a["hi"]
            blockers.append([(x0, y0, z0), (x1, y0, z1), (x1, y1, z1), (x0, y1, z0)])
    glass_faces = []
    for (x0, y, z0, x1, z1) in _merge_rects(glass_floors):
        room = _room_at(m, ((x0 + x1) / 2, y + 10, (z0 + z1) / 2))
        if room is None:
            report.warn(f"glass floor at ({x0}, {y}, {z0})..({x1}, {z1}): in no room (no waypoints on it)")
            continue
        glass_faces.append(Face([(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], None, (0, 1, 0), FLOOR, room,
                                "glass"))
    for corners in glass_strips:
        c = [sum(p[k] for p in corners) / 4 for k in range(3)]
        room = _room_at(m, (c[0], c[1] + 10, c[2]))
        if room is None:
            report.warn(f"glass strip at ({c[0]:.0f}, {c[1]:.0f}, {c[2]:.0f}): in no room (no waypoints on it)")
            continue
        glass_faces.append(Face(corners, None, (0, 1, 0), FLOOR, room, "glass"))
    # (no waypoints in the light padding rooms)
    wp_faces = [f for f in faces + glass_faces if not getattr(f.room, "padding", False)]
    wp_points, wp_links = [], {}
    if paths:
        wp_points, wp_links = waypoints.add_waypoints(m, wp_faces, pads, report, fixed=fixed, exclude=exclude,
                                                      blockers=blockers)
    pads_bytes = pads.write()

    # ---- setup ----
    sw = SetupWriter()
    sw.spawn_pads = spawn_pads
    if len(weapon_pads) > 16:
        report.warn(f"{len(weapon_pads)} weapon spots: only 16 weapon slots exist (the rest are dropped)")
    for i, (wp, cp) in enumerate(weapon_pads[:16]):
        sw.add_weapon(wp, i)
        if cp is not None:
            sw.add_ammo_crate(cp)
    sw.props += object_cmds
    sw.lifts = lift_activations
    setup_bytes = sw.build()

    report.info(f"{nrooms} rooms, {len(m.openings)} portals, {len(faces)} faces, "
                f"{sum(len(t) for t in tiles.rooms)} tiles, {len(pads.pads)} pads, {len(pads.waypoints)} waypoints, "
                f"{len(m.spawns)} spawns, {len(m.weapons)} weapon spots, {len(textures_used)} textures")
    report.info(f"files: bg {len(bg_bytes)} B, tiles {len(tiles_bytes)} B, pads {len(pads_bytes)} B, "
                f"setup {len(setup_bytes)} B")
    files = {"bg.bin": bg_bytes, "tiles.bin": tiles_bytes, "pads.bin": pads_bytes, "setup.bin": setup_bytes}
    extra = {"faces": faces, "points": wp_points, "links": wp_links}
    return files, report, extra


def _merge_rects(rects):
    """Glass floor panes (x0, y, z0, x1, z1) merged where two at one height
    share a whole edge: a row of panes becomes one floor, so the bots'
    waypoints are sampled along it (one pane alone gets one point, in its
    middle, which may be too far from the next pane's)."""
    rects = list(rects)
    merged = True
    while merged:
        merged = False
        for i in range(len(rects)):
            for j in range(i + 1, len(rects)):
                a, b = rects[i], rects[j]
                if a[1] != b[1]:
                    continue
                if a[2] == b[2] and a[4] == b[4] and (a[3] == b[0] or b[3] == a[0]):     # side by side in x
                    rects[i] = (min(a[0], b[0]), a[1], a[2], max(a[3], b[3]), a[4])
                elif a[0] == b[0] and a[3] == b[3] and (a[4] == b[2] or b[4] == a[2]):   # side by side in z
                    rects[i] = (a[0], a[1], min(a[2], b[2]), a[3], max(a[4], b[4]))
                else:
                    continue
                del rects[j]
                merged = True
                break
            if merged:
                break
    return rects


def _room_at(m, p):
    """The room whose box holds point p (the smallest, if boxes touch), or None."""
    inside = [r for r in m.rooms
              if not getattr(r, "padding", False) and all(r.lo[k] <= p[k] <= r.hi[k] for k in range(3))]
    return min(inside, key=lambda r: (r.hi[0] - r.lo[0]) * (r.hi[2] - r.lo[2]), default=None)


def _primary_size(bg, nrooms):
    """The primary data's size (BgFile.write lays it out the same way)."""
    size = 0x18 + 0x14 * (nrooms + 3)
    size += len(bg.lights_raw)
    size = (size + 3) & ~3
    size += len(bg.cmds_raw)
    size += 8 * (len(bg.portals) + 1)
    for count, pad, verts in bg.portal_groups:
        size += 4 + 12 * count
    return (size + 3) & ~3
