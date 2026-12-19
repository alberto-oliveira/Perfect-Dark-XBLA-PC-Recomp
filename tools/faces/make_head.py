# A photo face with a head of its own shape (character customization, tools/faces/README.md).
#
# make_face.py puts a photo on a donor head as it is. This tool also reshapes the head to the
# person's face, measured from several photos, and paints it from all of them:
#
#   python tools/faces/make_head.py <front photo> --profile <photo> [--side <photo> ...]
#          --donor <head> --slot N --name "Name" [--strength 1.0] [--shade 0] [--preview]
#
#   <front photo>  the face straight on (it gives most of the texture)
#   --profile      a side view (about 45-90 degrees): it gives depth AND the sides of the
#                  head (cheeks, sideburns), mirrored for the other side
#   --side         more turned photos (a three-quarter view): depth only (use it for a
#                  small or blurry photo)
#   --pitch        turns the face up by a few degrees (< 0: down), if it looks down or up
#   --strength     how far the head moves toward the measured shape (1 = all the way)
#   --shade        0-1: how much of the photo's broad light and shadow is replaced by the
#                  donor's (0 = the photo's own)
#   --bald         paints the donor's hair over with skin (pick a donor with short hair)
#   --grey-hair t  turns the donor's hair grey/white, 0-1 (an older person)
#   --hair-colour  tints the donor's hair: auto (the colour above the forehead in the front
#                  photo) or R,G,B (a blond person on a dark-haired donor)
#   --hair-volume  pushes the scalp out above the forehead, in eye distances (fuller hair)
#   --forehead     raises the hairline (the forehead stretched up), in eye distances
#   --preview      also renders the new head (front, three-quarter, side, back, top) and the texture
#
# Steps (each one is a function below):
#  1. The face detector (mediapipe) finds 478 points on every photo.
#  2. reconstruct(): the same points seen from several angles give their 3D positions.
#  3. donor_points(): the same 478 points on the donor's 3D mesh, found by the detector on
#     a front render of the donor (Blender), then traced back onto the mesh.
#  4. reshape(): the donor mesh is bent so its points move to the person's (the neck rim
#     stays, so the head still meets the body).
#  5. paint(): each texel of the face is traced to its spot on the new head, and that spot
#     is looked up in the photos (like projectors), each photo weighted by how squarely it
#     sees the spot.
#  6. face_files.py makes the slot's game files with the new shape (--shape) and texture.
#
# Needs Pillow, numpy, mediapipe with tools/faces/face_landmarker.task, and Blender (found on
# the PATH, or --blender). Run without python's -I flag (see make_face.py).
import argparse
import importlib.util
import json
import os
import shutil
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
MODELS = os.path.join(os.path.dirname(HERE), 'models')
sys.path.insert(0, MODELS)
from xbla_format import read_mesh, write_mesh  # noqa: E402

_spec = importlib.util.spec_from_file_location('make_face', os.path.join(HERE, 'make_face.py'))
mf = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(mf)  # the photo helpers: thin_plate, sample, load_photo, donor_texture, ...

GLASSES_TEXTURE = 0x1306
BLENDER_FALLBACK = r'F:\Apps\Blender Foundation\Blender 5.2\blender.exe'
# The face oval in mediapipe's numbering (forehead, around the cheeks, chin).
OVAL = [10, 338, 297, 332, 284, 251, 389, 356, 454, 323, 361, 288, 397, 365, 379, 378, 400, 377, 152, 148,
        176, 149, 150, 136, 172, 58, 132, 93, 234, 127, 162, 21, 54, 103, 67, 109]
# Points on the face's midline (nose, lips, chin, forehead): they find the middle of the face.
MIDLINE = [1, 2, 4, 5, 6, 8, 9, 10, 151, 152, 164, 168, 175, 195, 197, 199, 200]


# --- 1. Points on the photos ---------------------------------------------------------------

def detect(img):
    """The 478 face points of a photo: x, y in pixels and z (mediapipe's depth guess, in
    about the same unit as x; smaller = nearer the camera)."""
    import mediapipe as mp
    from mediapipe.tasks.python import BaseOptions, vision
    if not os.path.exists(mf.MODEL): sys.exit(f'the face detector model is missing: {mf.MODEL} (README.md)')
    det = vision.FaceLandmarker.create_from_options(
        vision.FaceLandmarkerOptions(base_options=BaseOptions(model_asset_path=mf.MODEL), num_faces=1))
    r = det.detect(mp.Image(image_format=mp.ImageFormat.SRGB, data=np.ascontiguousarray(np.asarray(img))))
    if not r.face_landmarks: return None
    return np.array([(p.x * img.width, p.y * img.height, p.z * img.width) for p in r.face_landmarks[0]])


# --- 2. 3D from several photos ---------------------------------------------------------------

def reconstruct(points):
    """3D positions of the 478 points from several photos (points[0] = the front one).

    Each photo is treated as a scaled orthographic camera: pixel = A @ X + t, A a 2x3 matrix
    whose rows are a rotation's first two rows times a scale. The front photo IS the frame
    (A = [[1,0,0],[0,1,0]]), so X is in its pixels, y down, z toward the back. Then, in
    turns: fit each other photo's camera to the current points, re-solve every point from
    all the photos (least squares, plus a weak pull to the detector's own depth guess), and
    make the face symmetric (each point averaged with its mirror partner).
    Returns X (478 x 3), the x of the face's midline, and the cameras [(A, t), ...]."""
    obs = [p[:, :2] for p in points]
    X0 = points[0].copy()
    n = len(X0)
    mid = X0[MIDLINE, 0].mean()
    mirrored = X0.copy(); mirrored[:, 0] = 2 * mid - mirrored[:, 0]
    partner = ((mirrored[:, None, :] - X0[None, :, :]) ** 2).sum(-1).argmin(1)
    half = np.sign(X0[:, 0] - mid)                  # -1 / +1: which half of the face; 0 = midline
    half[np.abs(X0[:, 0] - mid) < 0.03 * np.ptp(X0[:, 0])] = 0
    # In a turned photo the far half of the face is hidden: the detector guesses those points,
    # so they count little. The visible half is the one spread wider in that photo.
    weights = [np.ones(n)]
    for o in obs[1:]:
        spread = {h: np.ptp(o[half == h, 0]) for h in (-1, 1)}
        hidden = 1 if spread[1] < spread[-1] else -1
        weights.append(np.where(half == hidden, 0.05, 1.0))

    def fit_camera(X, x, w):
        H = np.hstack([X, np.ones((len(X), 1))]) * np.sqrt(w)[:, None]
        sol = np.linalg.lstsq(H, x * np.sqrt(w)[:, None], rcond=None)[0]
        U, S, Vt = np.linalg.svd(sol[:3].T, full_matrices=False)
        A = S.mean() * U @ Vt                          # the nearest scaled rotation
        t = ((x - X @ A.T) * w[:, None]).sum(0) / w.sum()
        return A, t

    X = X0.copy()
    for _ in range(60):
        cams = [(np.eye(3)[:2], np.zeros(2))] + [fit_camera(X, o, w) for o, w in zip(obs[1:], weights[1:])]
        new = np.empty_like(X)
        for i in range(n):
            rows = [A * np.sqrt(w[i]) for (A, _), w in zip(cams, weights)] + [np.array([[0, 0, 0.05]])]
            rhs = [(o[i] - t) * np.sqrt(w[i]) for (_, t), o, w in zip(cams, obs, weights)] + [np.array([0.05 * X0[i, 2]])]
            new[i] = np.linalg.lstsq(np.vstack(rows), np.concatenate(rhs), rcond=None)[0]
        mirror = new[partner].copy(); mirror[:, 0] = 2 * mid - mirror[:, 0]
        X = (new + mirror) / 2
    errors = [np.linalg.norm(X @ A.T + t - o, axis=1).mean() for (A, t), o in zip(cams, obs)]
    print('3D points: they miss the photos by', ', '.join(f'{e:.1f}' for e in errors), 'pixels on average')
    return X, mid, cams


# --- 3. The donor's points on its mesh ---------------------------------------------------------

def barycentric(pts, A, B, C):
    """Barycentric coordinates of the 2D points pts (n x 2) in the triangles A, B, C (m x 2
    each): an n x m x 3 array (all >= 0 = inside)."""
    v0, v1 = B - A, C - A
    den = v0[:, 0] * v1[:, 1] - v1[:, 0] * v0[:, 1]
    v2 = pts[:, None, :] - A[None]
    with np.errstate(divide='ignore', invalid='ignore'):
        l1 = (v2[..., 0] * v1[:, 1] - v1[:, 0] * v2[..., 1]) / den
        l2 = (v0[:, 0] * v2[..., 1] - v2[..., 0] * v0[:, 1]) / den
        return np.stack([1 - l1 - l2, l1, l2], -1)          # NaN for flat (zero-area) triangles


def blender_exe(a):
    exe = getattr(a, 'blender', None) or shutil.which('blender') or (BLENDER_FALLBACK if os.path.exists(BLENDER_FALLBACK) else None)
    if not exe: sys.exit('Blender not found: give --blender <blender.exe>')
    return exe


def head_glb(mesh, texture_upright, texture_id, work, name):
    """A .glb of a mesh with its face texture, for Blender (xblamesh.py glb)."""
    tex_dir = os.path.join(work, name + '_tex'); os.makedirs(tex_dir, exist_ok=True)
    texture_upright.save(os.path.join(tex_dir, f'tex_{texture_id:04X}.png'))
    mesh_path = os.path.join(work, name + '.bin'); open(mesh_path, 'wb').write(write_mesh(mesh))
    glb = os.path.join(work, name + '.glb')
    subprocess.check_call([sys.executable, '-I', os.path.join(MODELS, 'xblamesh.py'), 'glb', mesh_path, '-o', glb,
                           '--textures', tex_dir], stdout=subprocess.DEVNULL)
    return glb


def load_donor_mesh(d, unpack):
    """A donor's mesh (its donors.json entry d) with the sunglasses collapsed, as
    face_files.py does. Returns (mesh, all triangles, the face sub-mesh's triangles, the
    face texture number)."""
    face_tex = int(d['face_texture'], 16)
    mesh = read_mesh(open(os.path.join(unpack, 'files', f"file_{int(d['mesh'], 16):04X}.bin"), 'rb').read())
    tri_all = np.array(mesh['indices']).reshape(-1, 3)
    for s in mesh['subs']:
        if s['texture'] & 0x7FFF == GLASSES_TEXTURE:
            tri_all[s['first']:s['first'] + s['count']] = tri_all[s['first'], 0]
    mesh['indices'] = tri_all.ravel().tolist()
    face_sub = next(s for s in mesh['subs'] if s['texture'] & 0x7FFF == face_tex)
    return mesh, tri_all, tri_all[face_sub['first']:face_sub['first'] + face_sub['count']], face_tex


def texture_points(a, head, d, donor_img):
    """The detector's 478 points on a donor's face texture (pixels of the upright texture),
    found on a front render of the head and traced back onto the mesh (much more exact than
    the detector on the unwrapped texture, whose sides are stretched). Returns (points,
    found: a point is missing where it falls outside the face sub-mesh)."""
    mesh, _, tri, face_tex = load_donor_mesh(d, a.unpack)
    P = np.array([v['pos'] for v in mesh['verts']], float)
    UV = np.array([v['uv'] for v in mesh['verts']], float)
    pix, camera = donor_points(a, head, mesh, donor_img, face_tex, tempfile.mkdtemp(prefix='pdhead_'))
    _, uv, found = on_mesh(pix, camera, P, UV, tri)
    return uv * np.array(donor_img.size), found


def preview_sheet(a, mesh, texture, face_tex, work, extra=None):
    """Renders a head (Blender: front, three-quarter, side, back, top) wearing the face
    texture (upright), next to the texture: <work>/preview.png. extra: one more image for
    the sheet's last cell (instead of the texture)."""
    glb = head_glb(mesh, texture, face_tex, work, 'preview')
    prefix = os.path.join(work, 'preview')
    subprocess.check_call([blender_exe(a), '--background', '--factory-startup', '--python',
                           os.path.join(HERE, 'blender_head.py'), '--', 'preview', glb, prefix],
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    # Two rows: front, three-quarter, side; back, top, the texture.
    views = [Image.open(f'{prefix}_{v}.png').convert('RGB') for v in ('front', 'three', 'side', 'back', 'top')]
    views.append((extra or texture).resize((400, 400)))
    sheet = Image.new('RGB', (400 * 3, 400 * 2), 'black')
    for i, im in enumerate(views): sheet.paste(im, (400 * (i % 3), 400 * (i // 3)))
    sheet.save(prefix + '.png')
    return prefix + '.png'


def donor_points(a, head, mesh, texture_upright, face_tex, work):
    """The detector's 478 points on a front render of the donor (pixels), and the render's
    camera numbers. Cached in tools/faces/cache/front_<head>.json."""
    cache = os.path.join(mf.CACHE, f'front_{head}.json')
    if os.path.exists(cache):
        c = json.load(open(cache))
        return np.array(c['points']), c['camera']
    glb = head_glb(mesh, texture_upright, face_tex, work, 'donor')
    png = os.path.join(work, 'donor_front.png')
    subprocess.check_call([blender_exe(a), '--background', '--factory-startup', '--python',
                           os.path.join(HERE, 'blender_head.py'), '--', 'front', glb, png],
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    pts = detect(Image.open(png).convert('RGB'))
    if pts is None: sys.exit(f'the detector found no face on the front render of head {head}')
    camera = json.load(open(png + '.json'))
    os.makedirs(mf.CACHE, exist_ok=True)
    json.dump({'points': pts[:, :2].tolist(), 'camera': camera}, open(cache, 'w'))
    return pts[:, :2], camera


def on_mesh(pixels, camera, P, UV, tri):
    """Front-render pixels -> the front-most point of the mesh under each one: its 3D
    position and its texture position (u, v). Returns (positions, uvs, found)."""
    k = camera['size'] / camera['scale']
    cx, cy = camera['centre']
    xy = np.stack([(pixels[:, 0] - camera['size'] / 2) / k + cx, cy - (pixels[:, 1] - camera['size'] / 2) / k], 1)
    b = barycentric(xy, P[tri[:, 0], :2], P[tri[:, 1], :2], P[tri[:, 2], :2])
    inside = (b >= -1e-6).all(-1) & np.isfinite(b).all(-1)
    z = np.where(inside, (b * P[tri][:, :, 2][None]).sum(-1), -np.inf)
    t = z.argmax(1)
    found = np.isfinite(z.max(1))
    bb = b[np.arange(len(xy)), t][..., None]
    return (bb * P[tri[t]]).sum(1), (bb * UV[tri[t]]).sum(1), found


# --- 4. The new shape ------------------------------------------------------------------------

SIGMA = 1.4   # how far (glTF units) each point's move spreads over the mesh
RIDGE = 0.05  # smoothing: the detector's points are a little noisy


def reshape(P, tri_all, src, dst):
    """The mesh bent so the points src move to dst: each vertex moves by a smooth blend of
    the points' moves (Gaussian radial basis functions), fading out away from the face
    (nothing beyond 4 units from the nearest point) and at the neck rim (the bottom 1-3.5
    units, where the head meets the body). Returns the new positions, and the move field
    (a function: positions -> their moves) to move other points the same way."""
    K = np.exp(-((src[:, None] - src[None]) ** 2).sum(-1) / (2 * SIGMA ** 2))
    coef = np.linalg.solve(K + RIDGE * np.eye(len(src)), dst - src)

    def field(Q):
        move = np.exp(-((Q[:, None] - src[None]) ** 2).sum(-1) / (2 * SIGMA ** 2)) @ coef
        near = np.sqrt(((Q[:, None] - src[None]) ** 2).sum(-1).min(1))
        fade = np.clip((4.0 - near) / 3.0, 0, 1) * np.clip((Q[:, 1] - (P[:, 1].min() + 1.0)) / 2.5, 0, 1)
        return move * fade[:, None]

    P2 = P + field(P)
    return P2, field


def turned_normals(P, P2, N, tri_all):
    """The mesh's own normals, each turned by how the surface around it turned (so the
    artist's smoothing is kept where nothing moved). Vertices at the same position (UV
    seams) share their surface normal, so seams stay smooth."""
    key = {}
    ids = np.array([key.setdefault(tuple(np.round(p, 4)), len(key)) for p in P])

    def surface(Q):
        fn = np.cross(Q[tri_all[:, 1]] - Q[tri_all[:, 0]], Q[tri_all[:, 2]] - Q[tri_all[:, 0]])
        acc = np.zeros((len(key), 3))
        for j in range(3): np.add.at(acc, ids[tri_all[:, j]], fn)
        n = acc[ids]
        return n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-12)

    a, b = surface(P), surface(P2)
    axis = np.cross(a, b); s = np.linalg.norm(axis, axis=1, keepdims=True); c = (a * b).sum(1, keepdims=True)
    k = axis / (s + 1e-12)                                 # Rodrigues: turn N about k by the angle a -> b
    out = N * c + np.cross(k, N) * s + k * (k * N).sum(1, keepdims=True) * (1 - c)
    return out / (np.linalg.norm(out, axis=1, keepdims=True) + 1e-12)


# --- 5. The texture --------------------------------------------------------------------------

def surface_map(P2, UV, tri, size):
    """For every texel of the face sub-mesh: its 3D point on the new head and the surface's
    outward normal (NaN where no triangle covers it). Where texture areas overlap, the
    front-most facing triangle wins."""
    W, H = size
    pos = np.full((H, W, 3), np.nan)
    nrm = np.zeros((H, W, 3))
    facing = np.full((H, W), -2.0)
    TU = UV[tri] * np.array([W, H])
    for ti in range(len(tri)):
        A, B, C = TU[ti]
        lo = np.maximum(np.floor(np.minimum(np.minimum(A, B), C)).astype(int), 0)
        hi = np.minimum(np.ceil(np.maximum(np.maximum(A, B), C)).astype(int), [W - 1, H - 1])
        if (hi < lo).any(): continue
        yy, xx = np.mgrid[lo[1]:hi[1] + 1, lo[0]:hi[0] + 1]
        l = barycentric(np.stack([xx.ravel() + 0.5, yy.ravel() + 0.5], 1), A[None], B[None], C[None])[:, 0]
        inside = (l >= -0.02).all(1)
        if not inside.any(): continue
        # The game's meshes wind clockwise: the cross product points INTO the head.
        fn = -np.cross(P2[tri[ti, 1]] - P2[tri[ti, 0]], P2[tri[ti, 2]] - P2[tri[ti, 0]])
        fn /= np.linalg.norm(fn) + 1e-12
        ys, xs = yy.ravel()[inside], xx.ravel()[inside]
        win = facing[ys, xs] < fn[2]
        pos[ys[win], xs[win]] = l[inside][win] @ P2[tri[ti]]
        nrm[ys[win], xs[win]] = fn
        facing[ys[win], xs[win]] = fn[2]
    return pos, nrm


def paint(a, donor_img, pos, nrm, to_photo_frame, frame_normal, mid, cams, photos, texture_views,
          landmark_uv, landmark_residual, oval_uv, eye_uv, skin_uv, scalp_y, scalp_ramp, ears,
          low_face=None, ear_tris=()):
    """The face texture (upright, donor size): each texel looked up in the photos.

    to_photo_frame maps donor-space points into the reconstruction's frame (the front photo's
    pixels); camera v then gives the pixel in photo v. Each photo counts by how squarely it
    sees the spot (facing^6), but the front photo has priority: the others only count where
    it sees the surface at a steep angle (their lighting differs, and their shadows would
    smudge the face). Profile photos are also used mirrored, for the far side. The front
    photo's lookups get a correction that puts the 478 points exactly on the photo's own
    (the reshaped head only nearly matches them). With --bald the photos also cover the
    scalp (above scalp_y, the brows' top; the rest of the scalp is filled) and the sides of
    the face up to the ears (a clean-shaven, bald person: the donor's sideburns and stubble
    go); the ears (ears: their 3D centres and radius) keep the donor's texture, as their
    shape is the donor's."""
    W, H = donor_img.size
    base = np.asarray(donor_img, float)
    have = np.isfinite(pos[..., 0])
    X = np.full((H, W, 3), np.nan); X[have] = to_photo_frame(pos[have])
    Nf = np.zeros((H, W, 3)); Nf[have] = frame_normal(nrm[have])

    def facing(A, n):
        view = np.cross(A[0], A[1]); view /= np.linalg.norm(view)   # the camera's viewing direction
        return -(n @ view)

    # The front photo, corrected at the landmarks (a thin-plate field over the texture).
    xy = np.zeros((H, W, 2)); xy[have] = X[have][:, :2]
    sel = np.arange(len(landmark_uv))[::2]
    correction = mf.thin_plate(landmark_uv[sel], landmark_uv[sel] + landmark_residual[sel])
    yy, xx = np.mgrid[0:H, 0:W]
    grid = np.stack([xx, yy], -1).reshape(-1, 2).astype(float) + 0.5
    xy += (correction(grid) - grid).reshape(H, W, 2)
    colours = [mf.sample(np.asarray(photos[0], float), xy)]
    front_facing = facing(np.eye(3)[:2], Nf)
    weights = [np.clip(front_facing, 0, None) ** 6]
    seen = [front_facing]
    for v in texture_views:
        A, t = cams[v]
        img = np.asarray(photos[v], float)
        for mirror in (False, True):
            Xv, Nv = X.copy(), Nf.copy()
            if mirror:  # the far side: its mirror point on the visible side
                Xv[..., 0] = 2 * mid - Xv[..., 0]; Nv[..., 0] = -Nv[..., 0]
            p = np.zeros((H, W, 2)); p[have] = Xv[have] @ A.T + t
            colours.append(mf.sample(img, p))
            f = facing(A, Nv)
            weights.append(np.clip(f, 0, None) ** 6); seen.append(f)
    for i in range(1, len(weights)):
        weights[i] = weights[i] * np.clip((0.85 - front_facing) / 0.35, 0.03, 1)
    # Each other photo's colours moved to the front photo's, over the texels both see well.
    for i in range(1, len(colours)):
        both = have & (weights[0] > 0.3 ** 6) & (weights[i] > 0.3 ** 6)
        if both.sum() > 200:
            fm, fs = colours[0][both].mean(0), colours[0][both].std(0) + 1e-3
            vm, vs = colours[i][both].mean(0), colours[i][both].std(0) + 1e-3
            colours[i] = (colours[i] - vm) / vs * fs + fm
    total = sum(weights) + 1e-9
    face = sum(c * w[..., None] for c, w in zip(colours, weights)) / total[..., None]

    # Where the photo goes: the face oval (a little wider than the face when profiles give the
    # sides: the sideburns), soft edge, and only where some photo sees the surface.
    c = oval_uv.mean(0)
    wide = 1.1 if texture_views else 0.95
    mask = Image.new('L', (W, H), 0)
    ImageDraw.Draw(mask).polygon([tuple(c + (p - c) * np.array([wide, 0.95])) for p in oval_uv], fill=255)
    e = float(np.linalg.norm(eye_uv[0] - eye_uv[1]))
    mask = np.asarray(mask.filter(ImageFilter.GaussianBlur(0.22 * e)), float) / 255
    seen_well = np.clip(np.max(seen, axis=0) / 0.3, 0, 1)
    mask = np.clip((mask - 0.5) * 2, 0, 1) * have * seen_well

    # Skin: the photos' colours moved part of the way (--skin) to the donor's, so the face
    # meets the donor's neck and ears without a seam.
    inner = mask > 0.9
    if a.bald:
        # A bald scalp is in the photos too: they paint everything above the ears they see,
        # and the sides of the face back to the ears (the oval made wider), but not the ears.
        y = np.where(have, pos[..., 1], -np.inf)
        scalp = np.clip((y - scalp_y) / scalp_ramp, 0, 1)
        wide_oval = Image.new('L', (W, H), 0)
        ImageDraw.Draw(wide_oval).polygon([tuple(c + (p - c) * np.array([1.5, 0.95])) for p in oval_uv], fill=255)
        wide_oval = np.asarray(wide_oval.filter(ImageFilter.GaussianBlur(0.3 * e)), float) / 255
        centres, radius = ears
        ear_dist = np.min([np.linalg.norm(np.nan_to_num(pos) - c, axis=-1) for c in centres], axis=0)
        not_ear = np.clip((ear_dist - radius) / (0.5 * radius), 0, 1)
        mask = np.maximum(mask, np.maximum(scalp, wide_oval) * not_ear * seen_well * have)
    # The contrast changes by at most 10%: a freckled or stubbly donor would otherwise
    # exaggerate every shadow of the photo (a faint upper-lip shadow became a moustache).
    fm, fs = face[inner].mean(0), face[inner].std(0) + 1e-3
    bm, bs = base[inner].mean(0), base[inner].std(0) + 1e-3
    gain = np.clip((fs + (bs - fs) * a.skin) / fs, 0.9, 1.1)
    face = (face - fm) * gain + (fm + (bm - fm) * a.skin)
    if a.detail > 0:
        # --detail: the photos' wrinkles and folds made stronger (an older face loses them in
        # the resampling and the blend): the difference between the face and a blurred copy
        # of it (what is finer than the blur: lines, folds, bags under the eyes) added again,
        # `detail` times, at two sizes (fine lines and the broader folds).
        # The blur counts only the texels the face covers (a blur of face * m over a blur of m),
        # so the empty texels around it do not make the edge look like a fold.
        m = (have & np.isfinite(face).all(-1)).astype(float)[..., None]
        # Only where the front photo sees the face squarely: at the steep sides the turned
        # photos' faint marks (their backgrounds) would be made stronger too.
        square = np.clip((np.nan_to_num(front_facing) - 0.55) / 0.25, 0, 1)[..., None]
        face = np.nan_to_num(face)
        for r in (0.03 * e, 0.09 * e):
            num = blur_channels(np.concatenate([face * m, m], -1), r)
            soft = num[..., :3] / np.maximum(num[..., 3:], 1e-3)
            face = face + a.detail * 0.5 * (face - soft) * m * square
    if a.shade > 0:
        # Donor shading: the photo's broad brightness divided out, the donor's multiplied in.
        def lum(x): return x @ np.array([0.299, 0.587, 0.114])
        def blur(x, r): return np.asarray(Image.fromarray(np.clip(x, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r)), float)
        face = face * ((blur(lum(base), 0.35 * e) + 1) / (blur(lum(face), 0.35 * e) + 1))[..., None] ** a.shade
    hair = None
    if a.bald:
        hair = hair_mask(base, mask, skin_uv, e)
        # Above the ears everything is scalp: what the photos do not paint is filled whatever
        # its colour (the donor's crown can be skin-coloured, e.g. a thin whorl).
        crown = (scalp > 0.5) & (not_ear >= 1) & have & (mask < 0.9)
        hair |= crown
        print(f'bald: {int(crown.sum())} crown texels filled')
        # The texels no triangle uses are filled too, and never used as a source: the donor's
        # hair there (a whorl at the crown's UV edge) would bleed into the fill, and texture
        # filtering reads them at the edges.
        hair |= ~have
    donor = base
    if a.grey_hair > 0 or a.hair_rgb is not None:
        # The donor's hair tinted and/or greyed before the photos go over it, so the strands in the soft
        # edge between the two turn grey too. Not the lower face in front of the ears (below
        # the nose's bottom): the donor's stubble and the chin's shadows are not hair.
        nose_y, ear_z, forward = low_face
        p = np.nan_to_num(pos)
        lower_face = (p[..., 1] < nose_y) & (forward * (p[..., 2] - ear_z) > 0)
        greyed = hair_mask(base, mask, skin_uv, e, margin=False, label='grey hair') & have & ~lower_face
        # The ears: the donor's UV layout puts the top and back of each ear on texels in the
        # hair, so they would be tinted (and are hair-coloured on the donor itself). Those
        # texels (ear_tex: the ear's triangles drawn on the texture) are left out of the hair,
        # and painted further down with the skin of the ear beside them.
        centres, radius = ears
        ear_dist = np.min([np.linalg.norm(np.nan_to_num(pos) - c, axis=-1) for c in centres], axis=0)
        ear_img = Image.new('L', (W, H), 0)
        for t in ear_tris: ImageDraw.Draw(ear_img).polygon([tuple(q) for q in t], fill=255)
        ear_tex = np.asarray(ear_img.filter(ImageFilter.MaxFilter(3)), float) > 127
        greyed &= ~ear_tex
        donor = base
        if a.hair_rgb is not None: donor = tint_hair(donor, greyed, a.hair_rgb)
        if a.grey_hair > 0: donor = grey_hair(donor, greyed, a.grey_hair)
        # The texels no triangle uses are black, and texture filtering reads them at the UV
        # seams (the parting down the crown): fine under dark hair, a dark streak in white
        # hair. They take the colours next to them.
        donor = fill(donor, ~have)
    if a.forehead > 0:
        # --forehead, part 1: the photo also paints the temples beside the forehead (the face
        # oval made wider, above the eyes only) where it shows skin there; otherwise the
        # donor's hair comes down beside the forehead. Part 2 (raise_hairline) moves the
        # hairline up.
        wide_oval = Image.new('L', (W, H), 0)
        ImageDraw.Draw(wide_oval).polygon([tuple(c + (p - c) * np.array([1.3, 0.95])) for p in oval_uv], fill=255)
        wide_oval = np.asarray(wide_oval.filter(ImageFilter.GaussianBlur(0.15 * e)), float) / 255
        yy = np.arange(H, dtype=float)[:, None]
        above_eyes = np.clip((eye_uv[:, 1].mean() - yy) / (0.3 * e), 0, 1)
        skinlike = ~photo_hair(face, skin_uv, e)
        skinlike = np.asarray(Image.fromarray((skinlike * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2)), float) / 255
        mask = np.maximum(mask, wide_oval * above_eyes * skinlike * seen_well * have)
    out = donor * (1 - mask[..., None]) + face * mask[..., None]
    if a.grey_hair > 0 or a.hair_rgb is not None:
        # The ears' hair texels take the colour of the skin near the ear (not hair, not the
        # ear texels themselves): the ear's own drawing just below them in the texture.
        hole = ear_tex & (mask < 0.9)
        out = fill(out, hole, sources=have & ~greyed & ~ear_tex & (ear_dist < 2.5 * radius))
        print(f'ears: {int(hole.sum())} texels painted with skin')
    if a.forehead > 0:
        out = raise_hairline(out, have, oval_uv, eye_uv, a.forehead)
    debug = os.environ.get('PD_HEAD_DEBUG')
    if debug:
        # PD_HEAD_DEBUG=<folder>: the masks as images (white = 1), to see where each part of the
        # texture comes from: mask = the photos' share, seen = how well some photo sees the spot,
        # hair = what --bald fills, have = covered by the face sub-mesh.
        os.makedirs(debug, exist_ok=True)
        if a.grey_hair > 0 or a.hair_rgb is not None:
            # ears.png: distance from the nearer ear centre, white at the centre, black from 2 radii.
            Image.fromarray((np.clip(1 - ear_dist / (2 * radius), 0, 1) * 255).astype(np.uint8)).save(os.path.join(debug, 'ears.png'))
            Image.fromarray((greyed * 255).astype(np.uint8)).save(os.path.join(debug, 'tinted.png'))
        for k, m in (('mask', mask), ('seen', seen_well), ('have', have), ('hair', hair if hair is not None else 0 * mask)):
            Image.fromarray((np.clip(m * 1.0, 0, 1) * 255).astype(np.uint8)).save(os.path.join(debug, k + '.png'))
    if hair is not None:
        # The ears are not a source: their red would bleed into the scalp filled behind them.
        out = fill(out, hair, sources=~hair & (not_ear >= 1))
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


def photo_hair(img, skin_uv, e):
    """Where the photos' colours look like hair rather than skin (--forehead): compared in
    CIELAB with the photo's own skin on the forehead and cheeks (skin_uv), like hair_mask:
    yellower than skin (blond and brown hair), much paler and less colourful (white or
    pale blond), or darker and less colourful (dark hair)."""
    lab = mf.to_lab(np.asarray(Image.fromarray(np.clip(np.nan_to_num(img), 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2)), float))
    H, W = lab.shape[:2]
    yy, xx = np.mgrid[0:H, 0:W]
    patches = np.zeros((H, W), bool)
    for u, v in skin_uv:
        patches |= (xx - u) ** 2 + (yy - v) ** 2 < (0.2 * e) ** 2
    skin = lab[patches]
    skin_l = np.median(skin[:, 0])
    skin_c = np.median(np.hypot(skin[:, 1], skin[:, 2]))
    skin_hue = np.median(np.degrees(np.arctan2(skin[:, 2], skin[:, 1])))
    chroma = np.hypot(lab[..., 1], lab[..., 2])
    hue = np.degrees(np.arctan2(lab[..., 2], lab[..., 1]))
    return ((hue > skin_hue + 12) | ((lab[..., 0] > skin_l + 12) & (chroma < 0.8 * skin_c))
            | ((lab[..., 0] < skin_l - 12) & (chroma < 0.85 * skin_c)))


def raise_hairline(out, have, oval_uv, eye_uv, amount):
    """--forehead: a higher hairline, for a photo whose fringe comes down over the forehead.
    The texture is stretched upward between the brows and a line above the hairline: each
    row there takes its colours from a row nearer the brows. Counting the band's rows from
    the brows up as 0..1, the forehead (0 to the hairline) is stretched evenly so the
    photo's own hairline, with its shape, moves up by `amount` eye distances at the top of
    the face oval, and the hair above is squeezed evenly into the rest of the band (the
    bend between the two is in the hair, where it does not show). Rows above the band and below the
    brows do not move. Only the face's middle is stretched (full within 1.3 eye distances
    of the face's midline, none beyond 1.8), so the ears and the hair at the sides stay.
    Works in texture space: the face's UV island is upright, rows are about level."""
    H, W = out.shape[:2]
    e = float(np.linalg.norm(eye_uv[0] - eye_uv[1]))
    mid_u = float(eye_uv[:, 0].mean())
    brow_v = float(eye_uv[:, 1].mean()) - 0.3 * e               # about the brows' top
    hair_v = float(oval_uv[0][1])                              # point 10: the top of the face oval
    top_v = max(hair_v - 0.8 * e, 2.0)                         # the band's top: above the hairline
    span = brow_v - top_v
    t_h = (brow_v - hair_v) / span                             # where the hairline is in the band
    t_new = min(t_h + amount * e / span, 0.9)                  # where it should go
    yy, xx = np.mgrid[0:H, 0:W].astype(float) + 0.5
    t = np.clip((brow_v - yy) / span, 0, 1)
    src_t = np.where(t < t_new, t * t_h / t_new, t_h + (t - t_new) * (1 - t_h) / (1 - t_new))
    side = np.clip((np.abs(xx - mid_u) / e - 1.3) / 0.5, 0, 1)
    src_t = t + (src_t - t) * (1 - side * side * (3 - 2 * side))  # full in the middle, none at the sides
    src_v = np.where((yy < brow_v) & (yy > top_v), brow_v - src_t * span, yy)
    moved = mf.sample(out, np.stack([xx - 0.5, src_v - 0.5], -1))
    print(f'forehead: hairline raised {amount:g} eye distances (rows {top_v:.0f}-{brow_v:.0f}, '
          f'forehead stretched x{t_new / t_h:.2f})')
    return np.where(have[..., None] | (src_v != yy)[..., None], moved, out)


# Plain skin on the donor's face (forehead and cheeks, in mediapipe's numbering): what --bald
# compares colours with (the whole face would include brows, eyes and lips).
SKIN_POINTS = [151, 9, 108, 337, 50, 280, 205, 425, 117, 346]


def hair_mask(base, mask, skin_uv, eye_distance, margin=True, label='bald'):
    """Where the donor texture has hair (--bald): texels outside the face (mask < 0.9) whose
    colour is not skin, compared in CIELAB (the distances the eye sees) with small patches
    of plain skin on the donor's forehead and cheeks (skin_uv). Judged on a slightly
    blurred texture, and specks removed, so freckles do not count."""
    smooth = np.asarray(Image.fromarray(np.clip(base, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2)), float)
    lab = mf.to_lab(smooth)
    H, W = base.shape[:2]
    yy, xx = np.mgrid[0:H, 0:W]
    patches = np.zeros((H, W), bool)
    for u, v in skin_uv:
        patches |= (xx - u) ** 2 + (yy - v) ** 2 < (0.2 * eye_distance) ** 2
    skin = lab[patches]
    # Hair is grey/white (much less colourful than skin: its chroma, the length of a*, b, is
    # low), darker than skin AND less colourful (brown hair, its shadows), or more yellow
    # than skin (blond and brown hair: its hue angle, atan2(b, a), is larger). The ears'
    # folds are darker too, but as warm and red as skin, so they stay.
    chroma = np.hypot(lab[..., 1], lab[..., 2])
    hue = np.degrees(np.arctan2(lab[..., 2], lab[..., 1]))
    skin_l, skin_c = np.median(skin[:, 0]), np.median(np.hypot(skin[:, 1], skin[:, 2]))
    skin_hue = np.median(np.degrees(np.arctan2(skin[:, 2], skin[:, 1])))
    grey = chroma < 0.55 * skin_c
    dark = (lab[..., 0] < skin_l - 12) & (chroma < 0.85 * skin_c)
    yellow = hue > skin_hue + 12
    hair = (grey | dark | yellow) & (mask < 0.9)
    img = Image.fromarray((hair * 255).astype(np.uint8))
    img = img.filter(ImageFilter.MedianFilter(5))  # no specks
    if margin: img = img.filter(ImageFilter.MaxFilter(5))  # a margin (--bald: no hair left at the edge)
    hair = np.asarray(img, float) > 127
    print(f'{label}: {int(hair.sum())} hair texels')
    return hair


def grey_hair(out, hair, amount):
    """--grey-hair: the donor's hair (the texels of `hair`) turned grey/white for an
    older person. Each texel keeps its brightness relative to the others,
    so the strands stay, but it is lifted (dark brown hair would only become dark grey) and
    its colour taken out; `amount` 0-1 goes from the donor's hair to fully silver. The edge
    is soft (a blurred mask), so the skin at the hairline is not cut."""
    lum = out @ np.array([0.299, 0.587, 0.114])
    silver = np.clip(lum * (1 + 0.8 * amount) + 65 * amount, 0, 235)[..., None] * np.array([1.0, 0.98, 0.95])
    w = np.asarray(Image.fromarray((hair * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.5)), float) / 255
    w = (w * amount)[..., None]
    return out * (1 - w) + np.clip(silver, 0, 255) * w


def tint_hair(out, hair, colour):
    """--hair-colour: the donor's hair (the texels of `hair`) given the colour `colour` (R, G, B).
    Each texel keeps its brightness relative to the hair's median, so the strands and
    shadows stay; the ratio is softened (power 0.6) so a dark donor's highlights do not
    turn white. Soft edge like grey_hair."""
    lum = out @ np.array([0.299, 0.587, 0.114])
    rel = (lum / max(float(np.median(lum[hair])), 1.0)) ** 0.6
    tinted = np.clip(np.asarray(colour, float) * rel[..., None], 0, 255)
    w = np.asarray(Image.fromarray((hair * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.5)), float) / 255
    return out * (1 - w[..., None]) + tinted * w[..., None]


def photo_hair_colour(img, pts):
    """--hair-colour auto: the hair's colour in the front photo, the median of a patch just
    above the forehead (point 10, the top of the face oval): from 0.25 to 0.6 eye distances
    above it, 0.5 to either side, along the face's own up (chin -> forehead) so a tilted
    head is followed. Samples much darker than the rest (the background behind thin hair)
    are left out. Photos tend to show blond hair paler than it looks: give R,G,B if the
    result is too washed out."""
    p = pts[:, :2]
    e = np.linalg.norm(p[468] - p[473])
    up = (p[10] - p[152]) / np.linalg.norm(p[10] - p[152])
    side = np.array([-up[1], up[0]])
    arr = np.asarray(img, float)
    samples = []
    for k in np.linspace(0.25, 0.6, 8):
        for s in np.linspace(-0.5, 0.5, 9):
            x, y = (p[10] + (up * k + side * s) * e).astype(int)
            if 0 <= x < arr.shape[1] and 0 <= y < arr.shape[0]: samples.append(arr[y, x, :3])
    if not samples: sys.exit('--hair-colour auto: the front photo has no hair above the forehead; give R,G,B')
    samples = np.array(samples)
    lum = samples @ np.array([0.299, 0.587, 0.114])
    return np.median(samples[lum > 0.6 * np.median(lum)], 0)


def hair_volume(P2, moved, eye_3d, amount, ear_z, forward, start=0.25):
    """--hair-volume: the scalp pushed outward above the forehead, for fuller hair than the
    donor's. Each vertex moves away from a point inside the head (between the ears, at the
    brows' height), by `amount` eye distances at most, fading in from the top of the
    forehead (point 10) over 0.8 eye distances, so the face itself does not move. At the
    front (the fringe) the push also lifts and leans forward. The move depends only on the
    vertex's position, so vertices shared by two UV islands (the seams) move together.
    The push starts `start` eye distances above point 10 (point 10 is below the real
    hairline; with --forehead, at the raised hairline), and at the front it goes up and a little back, not forward: a fringe pushed
    forward overhangs the forehead and hides it from the front."""
    centre = np.array([moved[MIDLINE, 0].mean(), moved[[105, 334], 1].mean(), ear_z])
    d = P2 - centre
    radial = d / (np.linalg.norm(d, axis=1, keepdims=True) + 1e-9)
    t = np.clip((P2[:, 1] - moved[10, 1] - start * eye_3d) / (0.8 * eye_3d), 0, 1)
    w = t * t * (3 - 2 * t)                                  # smoothstep: no crease where it starts
    front = np.clip(forward * radial[:, 2], 0, 1)            # 1 straight ahead, 0 at the sides and back
    out = radial.copy()
    out[:, 2] *= np.where(forward * radial[:, 2] > 0, 0.3, 1.0)   # little forward push
    lift = np.array([0.0, 1.0, -0.3 * forward])                   # up and a little back
    move = amount * eye_3d * w[:, None] * (out + 0.6 * front[:, None] * lift)
    print(f'hair volume: {int((w > 0.01).sum())} vertices pushed out (largest {np.linalg.norm(move, axis=1).max():.2f} units)')
    return P2 + move


def blur_channels(x, r):
    """Gaussian blur of each channel of x (H x W x C; sigma r texels), by FFT on a zero-padded
    copy (zeros outside: fine for the normalised blurs fill() uses)."""
    h, w = x.shape[:2]
    pad = int(3 * r)
    H, W = h + 2 * pad, w + 2 * pad
    fy, fx = np.fft.fftfreq(H)[:, None], np.fft.rfftfreq(W)[None, :]
    kernel = np.exp(-2 * (np.pi * r) ** 2 * (fx ** 2 + fy ** 2))
    out = np.empty(x.shape, float)
    for i in range(x.shape[-1]):
        padded = np.zeros((H, W)); padded[pad:pad + h, pad:pad + w] = x[..., i]
        out[..., i] = np.fft.irfft2(np.fft.rfft2(padded) * kernel, s=(H, W))[pad:pad + h, pad:pad + w]
    return out


def fill(img, hole, sources=None):
    """img with the texels in `hole` painted from the colours around them (`sources`: the
    texels to take colours from, default all outside the hole): a blur of the source
    texels divided by a blur of the source mask, small blurs first so the nearest
    colours win (on a bald head: the scalp the photos painted, the skin of the face
    and neck), plus a little grain so it is not flat."""
    keep = (~hole if sources is None else sources).astype(float)
    filled = img.copy()
    done = ~hole
    for r in (4, 8, 16, 32, 64):
        num = blur_channels(np.concatenate([img * keep[..., None], keep[..., None]], -1), r)
        todo = ~done & (num[..., 3] > 0.02)
        filled[todo] = num[todo][:, :3] / num[todo][:, 3:]
        done |= todo
    grain = blur_channels(np.random.default_rng(0).normal(0, 1, img.shape[:2] + (1,)), 0.7)[..., 0]
    filled[hole] += 6 * grain[hole][:, None]
    soft = blur_channels(hole[..., None].astype(float), 2)
    return img * (1 - soft) + filled * soft


# --- Putting it together -----------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser(description='A photo face with a head reshaped to the person (several photos).')
    ap.add_argument('front', help='the face straight on')
    ap.add_argument('--profile', action='append', default=[], help='a side view: depth and the sides of the head')
    ap.add_argument('--side', action='append', default=[], help='another turned view: depth only')
    ap.add_argument('--donor', type=int, required=True, help='the donor head (donors.json; P in the game picks one)')
    ap.add_argument('--slot', type=int, required=True, help='the face slot (0-17)')
    ap.add_argument('--name', help='the face name (default: the front photo file name)')
    ap.add_argument('--pitch', type=float, default=0.0, help='turn the face up by this many degrees (< 0: down)')
    ap.add_argument('--strength', type=float, default=1.0, help='how far the head moves toward the measured shape (1.0)')
    ap.add_argument('--shade', type=float, default=0.0, help="0-1: the donor's light and shadow instead of the photo's (0)")
    ap.add_argument('--skin', type=float, default=0.6, help="0-1: how far the photos' colours move to the donor's (0.6)")
    ap.add_argument('-o', '--out', help='the work folder (default: tools\\faces\\out\\<name>_head)')
    ap.add_argument('--install', action='append', default=[], help="an override folder (default: the clone's game\\DataFiles\\override)")
    ap.add_argument('--bald', action='store_true', help="paint the donor's hair over with skin (for a bald person)")
    ap.add_argument('--detail', type=float, default=0.0, help="0-2: strengthen the photos' wrinkles and folds (an older face)")
    ap.add_argument('--grey-hair', type=float, default=0.0, help="0-1: turn the donor's hair grey/white (an older person)")
    ap.add_argument('--hair-colour', help="tint the donor's hair: auto (from the front photo) or R,G,B")
    ap.add_argument('--forehead', type=float, default=0.0, help='raise the hairline by this many eye distances (the forehead stretched up into the hair)')
    ap.add_argument('--hair-volume', type=float, default=0.0, help='push the scalp out above the forehead, in eye distances (fuller hair)')
    ap.add_argument('--preview', action='store_true', help='render the new head (Blender) into the work folder')
    ap.add_argument('--blender', help='blender.exe (default: on the PATH, else ' + BLENDER_FALLBACK + ')')
    ap.add_argument('--unpack', default=os.path.join(os.path.dirname(os.path.dirname(REPO)), 'pd-unpack'))
    ap.add_argument('--raw', default=os.path.join(REPO, 'game', 'DataFiles', 'Textures.raw'))
    a = ap.parse_args()
    if not a.profile and not a.side: sys.exit('give at least one turned photo (--profile or --side): one photo has no depth')
    name = a.name or os.path.splitext(os.path.basename(a.front))[0]
    work = os.path.abspath(a.out or os.path.join(HERE, 'out', f'{os.path.splitext(os.path.basename(a.front))[0]}_head'))
    os.makedirs(work, exist_ok=True)
    if not a.install: a.install = [os.path.join(REPO, 'game', 'DataFiles', 'override')]

    # The donor: its mesh and face texture.
    d = mf.load_donors()['heads'].get(str(a.donor))
    if not d: sys.exit(f'head {a.donor} has no entry in donors.json')
    mesh, tri_all, tri, face_tex = load_donor_mesh(d, a.unpack)
    P = np.array([v['pos'] for v in mesh['verts']], float)
    UV = np.array([v['uv'] for v in mesh['verts']], float)
    N = np.array([v['normal'] for v in mesh['verts']], float)
    donor_img = mf.donor_texture(d, a.unpack, a.raw)            # upright
    W, H = donor_img.size

    # 1-2. The photos' points, in 3D.
    files = [a.front] + a.profile + a.side
    photos = [mf.load_photo(f) for f in files]
    points = []
    for f, img in zip(files, photos):
        p = detect(img)
        if p is None: sys.exit(f'no face found in {f}')
        points.append(p)
    X, mid, cams = reconstruct(points)
    a.hair_rgb = None
    if a.hair_colour == 'auto':
        a.hair_rgb = photo_hair_colour(photos[0], points[0])
    elif a.hair_colour:
        a.hair_rgb = np.array([float(v) for v in a.hair_colour.split(',')])
    if a.hair_rgb is not None: print('hair colour: ' + ', '.join(f'{v:.0f}' for v in a.hair_rgb))

    # 3. The donor's points on its mesh.
    pix, camera = donor_points(a, a.donor, mesh, donor_img, face_tex, work)
    D, Duv, ok = on_mesh(pix, camera, P, UV, tri)
    print(f'donor head {a.donor}: {ok.sum()} of {len(ok)} points on the mesh')

    # The person's points in the donor's space: y up and z forward like the mesh, then the
    # rotation + scale + move that best fits them onto the donor's (so the size stays the
    # donor's and only the proportions change).
    J = X * np.array([1, -1, -1])
    jc, dc = J[ok].mean(0), D[ok].mean(0)
    U, S, Vt = np.linalg.svd((J[ok] - jc).T @ (D[ok] - dc))
    R = (U @ Vt).T
    scale = S.sum() / ((J[ok] - jc) ** 2).sum()

    def pitch_of(Q):
        # How far the face is turned down, in degrees: the forehead (point 10) ahead of the
        # chin (152), measured from upright.
        d = Q[10] - Q[152]
        return np.degrees(np.arctan2(d[2], d[1]))
    print(f'face pitch: {pitch_of((J - jc) @ R.T):+.1f} degrees, the donor {pitch_of(D):+.1f} (+ = turned down)')
    if a.pitch:
        # --pitch turns the person's face up (or down, < 0) around its middle before it is fitted:
        # a turn about the x axis that moves the forehead back and the chin forward. Put into R,
        # it turns the shape and the photos' projection together.
        t = np.radians(a.pitch)
        R = np.array([[1, 0, 0], [0, np.cos(t), np.sin(t)], [0, -np.sin(t), np.cos(t)]]) @ R
        print(f'face pitch after --pitch {a.pitch:+g}: {pitch_of((J - jc) @ R.T):+.1f} degrees')
    Jd = (J - jc) @ R.T * scale + dc
    to_frame = lambda Q: (((Q - dc) / scale) @ R + jc) * np.array([1, -1, -1])
    frame_normal = lambda n: (n @ R) * np.array([1, -1, -1])
    gap = np.linalg.norm(Jd[ok] - D[ok], axis=1)
    print(f'the face differs from the donor by {gap.mean():.2f} units on average (largest {gap.max():.2f})')

    # 4. The new shape.
    target = D[ok] + (Jd[ok] - D[ok]) * a.strength
    P2, field = reshape(P, tri_all, D[ok], target)
    print(f'reshaped: {int((np.linalg.norm(P2 - P, axis=1) > 0.05).sum())} of {len(P)} vertices moved '
          f'(largest {np.linalg.norm(P2 - P, axis=1).max():.2f} units)')
    moved = D + field(D)                                         # the points on the new head
    # With --bald, the scalp starts at the brows' top: the photos paint it where they see it,
    # and the rest of it is filled (it meets the face oval, so none of the donor's hairline is
    # left between the two).
    eye_3d = float(np.linalg.norm(moved[468] - moved[473]))
    scalp_y = float(moved[[105, 334], 1].mean())
    # The ears: on each side, the vertices that stick out furthest sideways between the nose's
    # bottom and the brows (the ears span about that height).
    band = (P2[:, 1] > moved[2, 1]) & (P2[:, 1] < moved[[105, 334], 1].mean())
    centres = []
    for side in (-1, 1):
        sel = np.where(band & (side * (P2[:, 0] - moved[MIDLINE, 0].mean()) > 0))[0]
        far = sel[side * P2[sel, 0] >= np.percentile(side * P2[sel, 0], 90)]
        centres.append(P2[far].mean(0))
    ears = (centres, 0.4 * eye_3d)
    # The ears' triangles (all three corners within 1.0 ear radius of an ear's centre), as
    # texture pixels: --grey-hair / --hair-colour paint them with skin.
    near = np.min([np.linalg.norm(P2 - c, axis=1) for c in centres], axis=0) < 1.0 * ears[1]
    ear_tris = [UV[f] * np.array([W, H]) for f in tri if near[f].all()]
    # --grey-hair leaves out the lower face: below the nose's bottom and in front of the ears
    # (forward = the side the nose tip is on).
    ear_z = float(np.mean([c[2] for c in centres]))
    forward = float(np.sign(moved[1, 2] - ear_z))
    low_face = (float(moved[2, 1]), ear_z, forward)
    if a.hair_volume:
        # Above the forehead only, so the points (moved) and the ears found above stay valid.
        P2 = hair_volume(P2, moved, eye_3d, a.hair_volume, ear_z, forward, max(0.25, a.forehead))
    N2 = turned_normals(P, P2, N, tri_all)
    shaped = dict(mesh, verts=[dict(v, pos=tuple(map(float, p)), normal=tuple(map(float, n)))
                               for v, p, n in zip(mesh['verts'], P2, N2)])
    shape_path = os.path.join(work, 'shape.bin')
    open(shape_path, 'wb').write(write_mesh(shaped))

    # 5. The texture.
    pos, nrm = surface_map(P2, UV, tri, (W, H))
    residual = (points[0][:, :2] - to_frame(moved)[:, :2])[ok]
    print(f'front photo on the new head: {np.linalg.norm(residual, axis=1).mean():.1f} pixels off at the points '
          f'(corrected)')
    profile_views = list(range(1, 1 + len(a.profile)))
    texture = paint(a, donor_img, pos, nrm, to_frame, frame_normal, mid, cams, photos, profile_views,
                    Duv[ok] * np.array([W, H]), residual, Duv[OVAL] * np.array([W, H]),
                    Duv[[468, 473]] * np.array([W, H]), Duv[SKIN_POINTS] * np.array([W, H]),
                    scalp_y, 0.25 * eye_3d, ears, low_face, ear_tris)
    texture.save(os.path.join(work, 'face_upright.png'))
    stored = os.path.join(work, 'face.png')
    texture.transpose(Image.FLIP_TOP_BOTTOM).save(stored)       # the game stores textures upside down

    # 6. The slot's game files.
    cmd = [sys.executable, '-I', os.path.join(HERE, 'face_files.py'), str(a.slot), stored, '--donor', str(a.donor),
           '--unpack', a.unpack, '--raw', a.raw, '-o', work, '--name', name, '--shape', shape_path]
    for folder in a.install: cmd += ['--install', folder]
    subprocess.check_call(cmd)

    if a.preview:
        print('preview:', preview_sheet(a, shaped, texture, face_tex, work))


if __name__ == '__main__':
    main()
