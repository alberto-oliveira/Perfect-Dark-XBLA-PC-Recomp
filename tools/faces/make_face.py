# Make a photo face (character customization, tools/faces/README.md).
#
# A face is a donor head whose face texture is replaced with a photo. This tool fits the
# photo onto the donor texture: 5 landmarks (left eye, right eye, the bottom of the nose,
# left and right mouth corner) on the photo are warped onto the same landmarks of the donor
# texture, its colours pulled towards the donor's skin, and blended
# in with a soft oval mask (the donor's hair, ears and neck stay). face_files.py then turns
# the result into the game files.
#
#   python tools/faces/make_face.py suggest <photo> [--top 8]
#       Rank the donors for the photo (face shape, skin, hair) and write a sheet of the photo
#       fitted on the best ones (tools/faces/out/<photo>_suggest.png).
#   python tools/faces/make_face.py tryon <photo> --install <override> [--count 6 | --donors 34,46]
#       Install the best donors in the free slots after the faces, to compare in the game.
#   python tools/faces/make_face.py make <photo> --donor <head> -o <face.png>
#          [--slot N --name "Name" --install <override> ...] [--skin 0.6] [--feather 0.25]
#          [--warp dense|five] [--preview]
#       Write the face texture (and with --slot, its game files via face_files.py). The dense
#       warp (default) fits ~150 of the detector's points instead of the 5 landmarks (see
#       make_face_dense); --preview renders the donor head wearing the face.
#   python tools/faces/make_face.py keep <photo> [--slot N --name "Name" -o <face.png> --install <override>]
#       Make a new face on the donor picked in the game (P on any head in a Character dialog
#       writes face_pick.txt in the override folder), then clear the "Try" slots. Defaults:
#       the first "Try" slot or the next free one, the photo's name, the clone's override.
#   python tools/faces/make_face.py clear <slot or range> --install <override>
#       Take face slots out of an override folder (the tries).
#   python tools/faces/make_face.py donor <head>
#       Click a donor texture's 5 landmarks by hand (donors.json).
# The photo's landmarks come from the face detector, shown to adjust (--auto: as found;
# --points x,y,...: given). --unpack and --raw default to F:\Workspace\pd-unpack and the
# clone's game\DataFiles\Textures.raw.
#
# Needs Pillow and numpy, and for the detector mediapipe plus its model (README.md). Run it
# without python's -I flag: -I hides packages installed with pip --user. "Left" and "right" are as seen in the picture.
#
# The game stores the head textures upside down; everything here works upright and flips
# the result back at the end.
import argparse
import json
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageFilter, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
MODELS = os.path.join(os.path.dirname(HERE), 'models')
DONORS = os.path.join(HERE, 'donors.json')
LANDMARKS = ['left eye (centre)', 'right eye (centre)', 'bottom of the nose (between the nostrils)',
             'left mouth corner', 'right mouth corner']


# --- Landmarks -------------------------------------------------------------------------

def click_points(image, title, initial=None):
    """Shows `image` (a PIL image) and returns the 5 landmarks clicked on it, in image
    pixels. A click places the next point; dragging a point moves it; dragging a box
    elsewhere zooms in on it (the image is then shown bigger, for precise clicks), Escape
    zooms back out; right click takes the last point back; Enter accepts once all 5 are
    placed. `initial`: points placed already (the face detector's), to adjust."""
    import tkinter as tk
    from PIL import ImageTk

    max_w, max_h = 900, 800  # the window's picture area
    root = tk.Tk()
    root.title(title)
    label = tk.Label(root, font=('Segoe UI', 12))
    label.pack()
    canvas = tk.Canvas(root, width=max_w, height=max_h, cursor='crosshair', highlightthickness=0)
    canvas.pack()
    points = [tuple(p) for p in (initial or [])]   # in image pixels
    view = [0.0, 0.0, float(image.width), float(image.height)]  # the shown part: x, y, w, h
    state = {'scale': 1.0, 'photo': None, 'drag': None, 'box': None, 'move': None}

    def to_screen(x, y):
        return (x - view[0]) * state['scale'], (y - view[1]) * state['scale']

    def to_image(sx, sy):
        return view[0] + sx / state['scale'], view[1] + sy / state['scale']

    def redraw():
        x, y, w, h = view
        scale = min(max_w / w, max_h / h)  # up or down: a small box is shown big
        state['scale'] = scale
        part = image.crop((round(x), round(y), round(x + w), round(y + h)))
        shown = part.resize((max(1, round(w * scale)), max(1, round(h * scale))), Image.LANCZOS)
        state['photo'] = ImageTk.PhotoImage(shown)  # kept, or Tk drops the picture
        canvas.config(width=shown.width, height=shown.height)
        canvas.delete('all')
        canvas.create_image(0, 0, anchor='nw', image=state['photo'])
        for i, (px, py) in enumerate(points):
            sx, sy = to_screen(px, py)
            canvas.create_oval(sx - 4, sy - 4, sx + 4, sy + 4, outline='red', width=2)
            canvas.create_text(sx + 9, sy - 9, text=str(i + 1), fill='red', font=('Segoe UI', 11, 'bold'))
        if len(points) < len(LANDMARKS):
            text = f'Click: {LANDMARKS[len(points)]}'
        else:
            text = 'Done: press Enter'
        label.config(text=text + '   (drag a point: move it, drag a box: zoom in, Esc: zoom out, '
                                 'right click: undo)')

    def on_press(e):
        # On a point (within 10 screen pixels): move it; elsewhere: a click or a zoom box.
        near = [i for i, p in enumerate(points)
                if (to_screen(*p)[0] - e.x) ** 2 + (to_screen(*p)[1] - e.y) ** 2 <= 100]
        if near:
            state['move'] = near[-1]
        else:
            state['drag'] = (e.x, e.y)

    def on_motion(e):
        if state['move'] is not None:
            points[state['move']] = to_image(e.x, e.y)
            redraw()
            return
        if not state['drag']: return
        x0, y0 = state['drag']
        if state['box']: canvas.delete(state['box'])
        state['box'] = canvas.create_rectangle(x0, y0, e.x, e.y, outline='yellow', dash=(4, 2))

    def on_release(e):
        if state['move'] is not None:
            state['move'] = None
            return
        if not state['drag']: return
        x0, y0 = state['drag']
        state['drag'] = None
        if state['box']: canvas.delete(state['box']); state['box'] = None
        if abs(e.x - x0) > 8 and abs(e.y - y0) > 8:  # a box: zoom in on it
            ax, ay = to_image(min(x0, e.x), min(y0, e.y))
            bx, by = to_image(max(x0, e.x), max(y0, e.y))
            ax, ay = max(0.0, ax), max(0.0, ay)
            bx, by = min(float(image.width), bx), min(float(image.height), by)
            if bx - ax >= 4 and by - ay >= 4: view[:] = [ax, ay, bx - ax, by - ay]
        elif len(points) < len(LANDMARKS):           # a click: the next point
            points.append(to_image(e.x, e.y))
        redraw()

    def on_undo(_e):
        if points: points.pop(); redraw()

    def on_zoom_out(_e):
        view[:] = [0.0, 0.0, float(image.width), float(image.height)]
        redraw()

    def on_done(_e=None):
        if len(points) == len(LANDMARKS): root.destroy()

    canvas.bind('<ButtonPress-1>', on_press)
    canvas.bind('<B1-Motion>', on_motion)
    canvas.bind('<ButtonRelease-1>', on_release)
    canvas.bind('<Button-3>', on_undo)
    root.bind('<Escape>', on_zoom_out)
    root.bind('<Return>', on_done)
    redraw()
    root.mainloop()
    if len(points) != len(LANDMARKS): sys.exit('cancelled: 5 points are needed')
    return points


def parse_points(text):
    v = [float(x) for x in text.split(',')]
    if len(v) != 2 * len(LANDMARKS): sys.exit(f'--points needs {2 * len(LANDMARKS)} numbers')
    return [(v[i], v[i + 1]) for i in range(0, len(v), 2)]


# --- The donor texture ------------------------------------------------------------------

def load_donors():
    return json.load(open(DONORS, encoding='utf-8'))


def donor_texture(donor, unpack, raw):
    """The donor's face texture, upright (RGB PIL image), exported with textures.py."""
    tex = int(donor['face_texture'], 16)
    out = tempfile.mkdtemp(prefix='pdface_')
    subprocess.check_call([sys.executable, '-I', os.path.join(MODELS, 'textures.py'), raw,
                           os.path.join(unpack, 'tex'), out, f'{tex:X}', '--opaque'], stdout=subprocess.DEVNULL)
    path = os.path.join(out, f'tex_{tex:04X}.png')
    if not os.path.exists(path): sys.exit(f'texture 0x{tex:04X} not found in {unpack}\\tex')
    return Image.open(path).convert('RGB').transpose(Image.FLIP_TOP_BOTTOM)


# --- The warp ---------------------------------------------------------------------------

def similarity(src, dst):
    """The rotation + uniform scale + move that best takes the points `src` to `dst`
    (least squares), as a function on arrays of points."""
    s, d = np.asarray(src, float), np.asarray(dst, float)
    sc, dc = s.mean(0), d.mean(0)
    a, b = s - sc, d - dc
    # In complex numbers the transform is z -> k z: k = sum(conj(a) b) / sum(|a|^2).
    za, zb = a[:, 0] + 1j * a[:, 1], b[:, 0] + 1j * b[:, 1]
    k = (np.conj(za) * zb).sum() / (np.abs(za) ** 2).sum()

    def apply(p):
        p = np.asarray(p, float)
        z = k * ((p[..., 0] - sc[0]) + 1j * (p[..., 1] - sc[1]))
        return np.stack([z.real + dc[0], z.imag + dc[1]], -1)
    return apply


def thin_plate(src, dst, smooth=0.0):
    """A smooth map that takes each point of `src` exactly to the same point of `dst` and
    bends as little as possible in between (a thin-plate spline). smooth > 0 lets it miss
    the points a little to bend less (for noisy points; in units of the kernel's mean size)."""
    s, d = np.asarray(src, float), np.asarray(dst, float)
    n = len(s)

    def kernel(r2):
        with np.errstate(divide='ignore', invalid='ignore'):
            return np.where(r2 > 0, r2 * np.log(r2) / 2, 0.0)  # r^2 log r

    K = kernel(((s[:, None, :] - s[None, :, :]) ** 2).sum(-1))
    P = np.hstack([np.ones((n, 1)), s])
    A = np.zeros((n + 3, n + 3))
    A[:n, :n], A[:n, n:], A[n:, :n] = K + smooth * np.abs(K).mean() * np.eye(n), P, P.T
    coef = np.linalg.solve(A, np.vstack([d, np.zeros((3, 2))]))

    def apply(p):
        p = np.asarray(p, float)
        U = kernel(((p[..., None, :] - s) ** 2).sum(-1))
        return U @ coef[:n] + coef[n] + p[..., :1] * coef[n + 1] + p[..., 1:2] * coef[n + 2]
    return apply


def sample(img, coords):
    """Bilinear samples of `img` (H x W x 3 floats) at `coords` (x, y), edges clamped."""
    h, w = img.shape[:2]
    x = np.clip(coords[..., 0], 0, w - 1.001)
    y = np.clip(coords[..., 1], 0, h - 1.001)
    x0, y0 = x.astype(int), y.astype(int)
    fx, fy = (x - x0)[..., None], (y - y0)[..., None]
    top = img[y0, x0] * (1 - fx) + img[y0, x0 + 1] * fx
    bottom = img[y0 + 1, x0] * (1 - fx) + img[y0 + 1, x0 + 1] * fx
    return top * (1 - fy) + bottom * fy


def face_mask(size, pts, feather):
    """The oval the photo replaces, from the donor landmarks: eyebrows to chin, a little
    inside the ears, its edge blurred by `feather` (a fraction of the eye distance)."""
    w, h = size
    eyes = (pts[0] + pts[1]) / 2
    mouth = (pts[3] + pts[4]) / 2
    e = np.linalg.norm(pts[1] - pts[0])
    top, bottom = eyes[1] - 0.75 * e, mouth[1] + 0.55 * e
    cx, cy = eyes[0] * 0.5 + mouth[0] * 0.5, (top + bottom) / 2
    rx, ry = 1.0 * e, (bottom - top) / 2
    yy, xx = np.mgrid[0:h, 0:w]
    inside = (((xx - cx) / rx) ** 2 + ((yy - cy) / ry) ** 2 <= 1).astype(np.uint8) * 255
    radius = float(max(1.0, feather * e))
    blurred = Image.fromarray(inside).filter(ImageFilter.GaussianBlur(radius))
    # Shrink by the blur so the soft edge ends at the oval, not past it.
    m = np.asarray(blurred, float) / 255
    return np.clip((m - 0.5) * 2, 0, 1)


def make_face(photo, photo_pts, donor_img, donor_pts, skin, feather):
    """The face texture (upright PIL image at the donor's size)."""
    P, D = np.asarray(photo_pts, float), np.asarray(donor_pts, float)
    w, h = donor_img.size
    # Each donor pixel looks up where it comes from in the photo: the spline goes from donor
    # space to photo space. Anchors around the face keep it from bending away from the
    # landmarks: they follow the plain similarity fit.
    sim = similarity(D, P)
    e = np.linalg.norm(D[1] - D[0])
    c = D.mean(0)
    ring = np.array([c + 2.2 * e * np.array([np.cos(a), np.sin(a)]) for a in np.linspace(0, 2 * np.pi, 8, endpoint=False)])
    src = np.vstack([D, ring])
    warp = thin_plate(src, np.vstack([P, sim(ring)]))
    yy, xx = np.mgrid[0:h, 0:w]
    coords = warp(np.stack([xx, yy], -1).reshape(-1, 2).astype(float)).reshape(h, w, 2)
    face = sample(np.asarray(photo.convert('RGB'), float), coords)
    base = np.asarray(donor_img, float)

    mask = face_mask((w, h), D, feather)
    # Skin colour: the photo's colour statistics inside the oval are moved towards the
    # donor's there (by `skin`, 0 = the photo's own colours, 1 = the donor's), so the face
    # meets the donor's neck and ears without a seam of a different tone.
    inner = mask > 0.9
    if inner.any() and skin > 0:
        fm, fs = face[inner].mean(0), face[inner].std(0) + 1e-3
        bm, bs = base[inner].mean(0), base[inner].std(0) + 1e-3
        matched = (face - fm) / fs * (fs + (bs - fs) * skin) + (fm + (bm - fm) * skin)
        face = matched
    out = base * (1 - mask[..., None]) + face * mask[..., None]
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


# --- The dense warp ---------------------------------------------------------------------
# The 5 landmarks only pin the eyes, the nose's bottom and the mouth corners: between them the
# photo is bent smoothly, so the nostrils, the lips' outline, the brows and the jaw land
# roughly. The dense warp pins ~150 of the detector's 478 points instead (eyes, brows, nose,
# lips and the face outline), found on the photo and on the donor. The donor's are found on a
# front render of the donor head and traced back onto its texture (make_head.py does the
# same): the detector reads the unwrapped texture badly, as its sides are stretched.

_mh = None


def make_head_module():
    """make_head.py (it holds the Blender and mesh helpers), loaded once."""
    global _mh
    if _mh is None:
        import importlib.util
        spec = importlib.util.spec_from_file_location('make_head', os.path.join(HERE, 'make_head.py'))
        _mh = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(_mh)
    return _mh


def thinned(points, order, gap):
    """The indices of `order` kept so that no two kept points are closer than `gap` (the
    first of each close pair wins): points too close together let the spline fold."""
    kept = []
    for i in order:
        if all(np.linalg.norm(points[i] - points[j]) >= gap for j in kept):
            kept.append(i)
    return kept


def make_face_dense(photo, L, donor_img, Dd, found, skin, feather):
    """The face texture (upright PIL image at the donor's size) from the photo's 478 points L
    and the donor texture's (Dd; found: which the donor has). Returns (image, folded share)."""
    from PIL import ImageDraw
    w, h = donor_img.size
    oval = make_head_module().OVAL
    e = np.linalg.norm(Dd[473] - Dd[468])
    # The points: the face outline first (it holds the edge), then the features; none closer
    # than 6% of the eye distance on the donor texture.
    order = [i for i in oval + inner_indices() if found[i]]
    sel = thinned(Dd, list(dict.fromkeys(order)), 0.06 * e)
    src, dst = Dd[sel], L[sel]
    # A ring of anchors around the face that follow the plain similarity fit (as make_face),
    # so the hair and ears around the face are not bent.
    sim = similarity(src, dst)
    c = Dd[oval].mean(0)
    ring = np.array([c + 2.6 * e * np.array([np.cos(t), np.sin(t)]) for t in np.linspace(0, 2 * np.pi, 12, endpoint=False)])
    warp = thin_plate(np.vstack([src, ring]), np.vstack([dst, sim(ring)]), smooth=0.002)
    yy, xx = np.mgrid[0:h, 0:w]
    coords = warp(np.stack([xx, yy], -1).reshape(-1, 2).astype(float)).reshape(h, w, 2)
    face = sample(np.asarray(photo.convert('RGB'), float), coords)
    base = np.asarray(donor_img, float)

    # The mask: the face outline itself (slightly inside it), its edge blurred by `feather`.
    m = Image.new('L', (w, h), 0)
    ImageDraw.Draw(m).polygon([tuple(c + (p - c) * 0.95) for p in Dd[oval]], fill=255)
    m = np.asarray(m.filter(ImageFilter.GaussianBlur(float(max(1.0, feather * e)))), float) / 255
    mask = np.clip((m - 0.5) * 2, 0, 1)

    # A fold: where the map turns the texture over (its Jacobian's determinant <= 0), the
    # photo would show mirrored. Counted inside the mask, as a check.
    dx, dy = np.gradient(coords[..., 0], axis=1), np.gradient(coords[..., 1], axis=1)
    ex, ey = np.gradient(coords[..., 0], axis=0), np.gradient(coords[..., 1], axis=0)
    folded = float(((dx * ey - dy * ex) <= 0)[mask > 0.5].mean())

    inner = mask > 0.9
    if inner.any() and skin > 0:  # the skin colour, as make_face
        fm, fs = face[inner].mean(0), face[inner].std(0) + 1e-3
        bm, bs = base[inner].mean(0), base[inner].std(0) + 1e-3
        face = (face - fm) / fs * (fs + (bs - fs) * skin) + (fm + (bm - fm) * skin)
    out = base * (1 - mask[..., None]) + face * mask[..., None]
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)), folded


def dense_photo_points(pts, L):
    """The photo's 478 points, moved by the hand corrections of the 5 landmarks: each
    landmark dragged away from where the detector put it takes the points around it along,
    fading with the distance (a Gaussian, about a third of the eye distance wide), so a
    corrected mouth corner moves that corner of the lips, not the whole face."""
    found = np.asarray(five_points(L), float)
    moved = np.asarray(pts, float) - found
    if np.abs(moved).max() < 0.5: return L
    sigma = 0.35 * np.linalg.norm(found[1] - found[0])
    near = np.exp(-((L[:, None] - found[None]) ** 2).sum(-1) / (2 * sigma ** 2))   # 478 x 5
    return L + near @ moved


# --- The face detector ------------------------------------------------------------------
# mediapipe's face landmarker finds 478 points on a face: it places the 5 landmarks on a
# photo (to check and adjust, not to click from scratch), and gives the face shapes the
# donor ranking compares. Optional: without it, make clicks as before.

MODEL = os.path.join(HERE, 'face_landmarker.task')
MODEL_URL = ('https://storage.googleapis.com/mediapipe-models/face_landmarker/face_landmarker/'
             'float16/1/face_landmarker.task')
_detector = None


def detector():
    global _detector
    if _detector is None:
        try:
            import mediapipe as mp
            from mediapipe.tasks.python import BaseOptions, vision
        except ImportError:
            return None
        if not os.path.exists(MODEL):
            sys.exit(f'the face detector model is missing: download {MODEL_URL} to {MODEL}')
        options = vision.FaceLandmarkerOptions(base_options=BaseOptions(model_asset_path=MODEL), num_faces=1)
        _detector = (mp, vision.FaceLandmarker.create_from_options(options))
    return _detector


def landmarks(img):
    """The 478 face points (x, y in pixels) of the face in `img`, or None (no face, or no
    mediapipe)."""
    d = detector()
    if d is None: return None
    mp, det = d
    result = det.detect(mp.Image(image_format=mp.ImageFormat.SRGB, data=np.ascontiguousarray(np.asarray(img.convert('RGB')))))
    if not result.face_landmarks: return None
    return np.array([(p.x * img.width, p.y * img.height) for p in result.face_landmarks[0]])


def five_points(L):
    """The 5 landmarks from the 478: iris centres (468, 473), below the nose (2), mouth
    corners (61, 291); left and right as seen in the picture."""
    eyes = sorted([tuple(L[468]), tuple(L[473])])
    mouth = sorted([tuple(L[61]), tuple(L[291])])
    return [eyes[0], eyes[1], tuple(L[2]), mouth[0], mouth[1]]


def inner_indices():
    """The points of the eyes, brows, nose and lips: the shape the ranking compares (the
    face outline is left out: a texture's unwrap stretches it)."""
    from mediapipe.tasks.python import vision
    c = vision.FaceLandmarksConnections
    groups = [c.FACE_LANDMARKS_LIPS, c.FACE_LANDMARKS_LEFT_EYE, c.FACE_LANDMARKS_RIGHT_EYE,
              c.FACE_LANDMARKS_LEFT_EYEBROW, c.FACE_LANDMARKS_RIGHT_EYEBROW, c.FACE_LANDMARKS_NOSE]
    return sorted({i for g in groups for conn in g for i in (conn.start, conn.end)})


# --- Ranking the donors -------------------------------------------------------------------
# Each donor is compared with the photo on three things, each a distance (0 = the same):
#   shape: the eyes, brows, nose and lips of both, aligned (move, turn, scale), the mean
#          gap left between matching points, in eye distances;
#   skin:  the colour of both cheeks (CIELAB distance);
#   hair:  the colour just above the forehead (CIELAB distance; a bald head gives skin).
# Each is divided by its median over all donors, so the three weigh alike, then summed
# (hair counts 0.6: a photo's hair is often lit differently or cut off).

CACHE = os.path.join(HERE, 'cache')  # the donor textures and their landmarks (gitignored)


def to_lab(rgb):
    """sRGB (0-255) to CIELAB, for colour distances that match what the eye sees."""
    c = np.asarray(rgb, float) / 255
    c = np.where(c > 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)
    xyz = c @ np.array([[0.4124, 0.2126, 0.0193], [0.3576, 0.7152, 0.1192], [0.1805, 0.0722, 0.9505]])
    xyz /= np.array([0.9505, 1.0, 1.089])
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)


def patch_colour(img, centre, radius):
    """The mean colour (CIELAB) of a disc of `img`."""
    a = np.asarray(img, float)
    h, w = a.shape[:2]
    yy, xx = np.mgrid[0:h, 0:w]
    disc = (xx - centre[0]) ** 2 + (yy - centre[1]) ** 2 <= radius ** 2
    return to_lab(a[disc].mean(0)) if disc.any() else np.zeros(3)


def describe(img, L):
    """What the ranking compares, from an image and its 478 points."""
    e = np.linalg.norm(L[473] - L[468])
    skin = (patch_colour(img, L[205], 0.15 * e) + patch_colour(img, L[425], 0.15 * e)) / 2  # both cheeks
    up = L[10] - L[152]  # chin -> forehead
    hair = patch_colour(img, L[10] + up / np.linalg.norm(up) * 0.45 * e, 0.2 * e)
    return {'shape': L[inner_indices()], 'skin': skin, 'hair': hair}


def shape_gap(a, b):
    """The mean gap between matching points once `a` is aligned onto `b`, in eye spans."""
    fit = similarity(a, b)
    return float(np.linalg.norm(fit(a) - b, axis=1).mean() / (np.linalg.norm(b[1] - b[0]) + 1e-6))


def donor_features(donors, unpack, raw):
    """Each donor's upright face texture and description, cached in tools/faces/cache."""
    os.makedirs(CACHE, exist_ok=True)
    missing = [d['face_texture'] for d in donors.values()
               if not os.path.exists(os.path.join(CACHE, f"tex_{int(d['face_texture'], 16):04X}.png"))]
    if missing:  # textures.py takes a list: one run for all of them
        subprocess.check_call([sys.executable, '-I', os.path.join(MODELS, 'textures.py'), raw,
                               os.path.join(unpack, 'tex'), CACHE, ','.join(missing), '--opaque'], stdout=subprocess.DEVNULL)
    marks_path = os.path.join(CACHE, 'landmarks.json')
    marks = json.load(open(marks_path)) if os.path.exists(marks_path) else {}
    out = {}
    for head, d in donors.items():
        tex = f"{int(d['face_texture'], 16):04X}"
        img = Image.open(os.path.join(CACHE, f'tex_{tex}.png')).convert('RGB').transpose(Image.FLIP_TOP_BOTTOM)
        if tex not in marks:
            L = landmarks(img)
            marks[tex] = None if L is None else L.round(2).tolist()
        if marks[tex] is None: continue
        L = np.array(marks[tex])
        out[head] = {'img': img, 'features': describe(img, L)}
    json.dump(marks, open(marks_path, 'w'))
    return out


def rank_donors(photo, L, donors, unpack, raw):
    """[(score, head, parts)] best first."""
    mine = describe(photo, L)
    feats = donor_features(donors, unpack, raw)
    rows = []
    for head, f in feats.items():
        theirs = f['features']
        rows.append((head, {'shape': shape_gap(mine['shape'], theirs['shape']),
                            'skin': float(np.linalg.norm(mine['skin'] - theirs['skin'])),
                            'hair': float(np.linalg.norm(mine['hair'] - theirs['hair']))}))
    med = {k: np.median([r[1][k] for r in rows]) + 1e-6 for k in ('shape', 'skin', 'hair')}
    weight = {'shape': 1.0, 'skin': 1.0, 'hair': 0.6}
    scored = [(sum(weight[k] * parts[k] / med[k] for k in weight), head, parts) for head, parts in rows]
    return sorted(scored), feats


# --- Commands ---------------------------------------------------------------------------

def load_photo(path):
    # Phone photos often keep their rotation in EXIF data: apply it, or the photo shows sideways.
    return ImageOps.exif_transpose(Image.open(path)).convert('RGB')


def photo_points(a, photo):
    """The photo's 5 landmarks: --points, else the detector's, checked in the click window
    (unless --auto), else clicked."""
    L = landmarks(photo)
    if a.points: return parse_points(a.points), L   # L: for the dense warp (None: no detector)
    found = five_points(L) if L is not None else None
    if L is None: print('no face found by the detector (or mediapipe missing): click the points')
    if found and getattr(a, 'auto', False): return found, L
    return click_points(photo, 'Photo: check the 5 landmarks (drag to adjust)', found), L


def run_face_files(a, slot, png, donor, name):
    cmd = [sys.executable, '-I', os.path.join(HERE, 'face_files.py'), str(slot), png, '--donor', str(donor),
           '--unpack', a.unpack, '--raw', a.raw, '-o', a.files or os.path.dirname(os.path.abspath(png)), '--name', name]
    for folder in a.install: cmd += ['--install', folder]
    subprocess.check_call(cmd)


def save_face(face, out):
    """The face texture as the game stores it (upside down), and an upright one to look at."""
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    face.save(os.path.splitext(out)[0] + '_upright.png')
    face.transpose(Image.FLIP_TOP_BOTTOM).save(out)


def cmd_donor(a):
    data = load_donors()
    d = data['heads'].get(str(a.head))
    if not d: sys.exit(f'head {a.head} has no entry in donors.json (add its n64, mesh and face_texture first)')
    img = donor_texture(d, a.unpack, a.raw)
    pts = parse_points(a.points) if a.points else click_points(img, f'Donor head {a.head}: click the 5 landmarks',
                                                               d.get('points'))
    d['points'] = [[round(x, 1), round(y, 1)] for x, y in pts]
    with open(DONORS, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, indent=1)
        f.write('\n')
    print(f'head {a.head}: landmarks saved in donors.json: {d["points"]}')


def cmd_make(a):
    d = load_donors()['heads'].get(str(a.donor))
    if not d: sys.exit(f'head {a.donor} has no entry in donors.json')
    if not d.get('points'): sys.exit(f'head {a.donor} has no landmarks yet: run "make_face.py donor {a.donor}" first')
    photo = load_photo(a.photo)
    pts, L = photo_points(a, photo)
    donor_img = donor_texture(d, a.unpack, a.raw)
    if a.warp == 'dense' and L is None:
        print('the dense warp needs the face detector to find the face: using the 5 points')
        a.warp = 'five'
    if a.warp == 'dense':
        mh = make_head_module()
        Dd, found = mh.texture_points(a, a.donor, d, donor_img)
        face, folded = make_face_dense(photo, dense_photo_points(pts, L), donor_img, Dd, found, a.skin, a.feather)
        print(f'dense warp: {found.sum()} donor points; {100 * folded:.2f}% of the face folded '
              f'(should be 0: if not, try --warp five)')
    else:
        face = make_face(photo, pts, donor_img, d['points'], a.skin, a.feather)
    save_face(face, a.out)
    print(f'face texture written: {a.out} (upright preview beside it)')
    print('photo points:', ','.join(f'{x:.0f},{y:.0f}' for x, y in pts))
    if a.slot is not None:
        run_face_files(a, a.slot, a.out, a.donor, a.name or f'Face {a.slot + 1}')
    if a.preview:
        mh = make_head_module()
        mesh, _, _, face_tex = mh.load_donor_mesh(d, a.unpack)
        work = os.path.splitext(os.path.abspath(a.out))[0] + '_preview'
        os.makedirs(work, exist_ok=True)
        print('preview:', mh.preview_sheet(a, mesh, face, face_tex, work))


def ranked(a, photo):
    """The photo's points and the donors, best match first."""
    pts, L = photo_points(a, photo)
    if L is None:
        L = landmarks(photo)
        if L is None: sys.exit('the ranking needs the face detector (pip install mediapipe) and a face it can find')
    donors = load_donors()['heads']
    scored, feats = rank_donors(photo, L, donors, a.unpack, a.raw)
    return pts, donors, scored, feats


def cmd_suggest(a):
    photo = load_photo(a.photo)
    pts, donors, scored, feats = ranked(a, photo)
    print(f'{"rank":>4} {"head":>4}  {"score":>5}  {"shape":>5} {"skin":>5} {"hair":>5}  description')
    for i, (score, head, parts) in enumerate(scored[:a.top]):
        d = donors[head]
        print(f'{i + 1:>4} {head:>4}  {score:5.2f}  {parts["shape"]:5.3f} {parts["skin"]:5.1f} {parts["hair"]:5.1f}  '
              f'{d["name"]}{" (sunglasses removed)" if d.get("sunglasses") else ""}')
    # A sheet of the photo fitted onto each of the best donors, around the face.
    W, cols = 256, 4
    top = scored[:a.top]
    sheet = Image.new('RGB', (W * cols, (W + 18) * ((len(top) + cols - 1) // cols)), 'black')
    from PIL import ImageDraw
    draw = ImageDraw.Draw(sheet)
    for i, (score, head, _) in enumerate(top):
        D = np.asarray(donors[head]['points'], float)
        face = make_face(photo, pts, feats[head]['img'], D, a.skin, a.feather)
        e = np.linalg.norm(D[1] - D[0]); c = D.mean(0)
        box = (c[0] - 1.9 * e, c[1] - 2.1 * e, c[0] + 1.9 * e, c[1] + 1.7 * e)  # hair to chin
        x, y = (i % cols) * W, (i // cols) * (W + 18)
        sheet.paste(face.crop(tuple(round(v) for v in box)).resize((W, W), Image.LANCZOS), (x, y + 18))
        draw.text((x + 4, y + 3), f'{i + 1}. head {head}  ({score:.2f})', fill='white')
    out = a.out or os.path.join(HERE, 'out', os.path.splitext(os.path.basename(a.photo))[0] + '_suggest.png')
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    sheet.save(out)
    print('sheet of the best matches:', out)
    print('photo points:', ','.join(f'{x:.0f},{y:.0f}' for x, y in pts))


def slot_range(text):
    lo, _, hi = text.partition('-')
    return list(range(int(lo), int(hi or lo) + 1))


def cmd_tryon(a):
    photo = load_photo(a.photo)
    if a.slots:
        slots = slot_range(a.slots)
    else:  # the slots after the faces the (first) override folder lists, so none is left empty
        import tomllib
        path = os.path.join(a.install[0], 'faces.toml') if a.install else ''
        first = len(tomllib.load(open(path, 'rb')).get('face', [])) if os.path.exists(path) else 0
        slots = list(range(first, min(first + a.count, 18)))
        if not slots: sys.exit('no free face slot (18 in all): clear some first')
    if a.donors:
        pts, _ = photo_points(a, photo)
        donors = load_donors()['heads']
        heads = a.donors.split(',')
        feats = None
    else:
        pts, donors, scored, feats = ranked(a, photo)
        heads = [head for _, head, _ in scored[:len(slots)]]
    stem = os.path.splitext(os.path.basename(a.photo))[0]
    for i, (slot, head) in enumerate(zip(slots, heads)):
        d = donors[head]
        img = feats[head]['img'] if feats else donor_texture(d, a.unpack, a.raw)
        png = os.path.join(HERE, 'out', f'{stem}_try{i + 1}_head{head}.png')
        save_face(make_face(photo, pts, img, d['points'], a.skin, a.feather), png)
        run_face_files(a, slot, png, head, f'Try {i + 1}: head {head}')
    used = f'{slots[0]}-{slots[len(heads) - 1]}'
    print(f'installed: slots {used} = tries 1-{len(heads)} (heads {", ".join(heads)}). '
          f'Keep one with "make ... --donor <head> --slot <its real slot>", then "clear {used}".')
    print('photo points:', ','.join(f'{x:.0f},{y:.0f}' for x, y in pts))


def cmd_clear(a):
    """Takes face slots out of the override folders: their files, and their faces.toml
    entries (the last ones dropped, one in the middle left as a placeholder)."""
    sys.path.insert(0, HERE)
    import tomllib
    from face_files import ids, write_faces_toml
    slots = slot_range(a.slots)
    for folder in a.install:
        for slot in slots:
            n64, mesh, tex = ids(slot)
            for name in (f'file_{n64:04X}.bin', f'file_{mesh:04X}.bin', f'tex_{tex:04X}.bin', f'tex_{tex:04X}.hdr'):
                path = os.path.join(folder, name)
                if os.path.exists(path): os.remove(path)
        path = os.path.join(folder, 'faces.toml')
        if not os.path.exists(path): continue
        faces = tomllib.load(open(path, 'rb')).get('face', [])
        for slot in slots:
            if slot < len(faces): faces[slot] = None
        while faces and faces[-1] is None: faces.pop()
        write_faces_toml(path, [f or {'name': f'Face {i + 1}', 'donor': 17} for i, f in enumerate(faces)])
        print(f'{folder}: slots {a.slots} cleared, {len(faces)} faces left')


def cmd_keep(a):
    """The donor picked in the game (P on any head in a Character dialog writes
    face_pick.txt in the override folder): the new face made on it, then the tries
    cleared. Without --slot the face takes the first "Try" slot, or the slot after the
    faces listed; without --name it is named after the photo."""
    import tomllib
    path = os.path.join(a.install[0], 'face_pick.txt')
    if not os.path.exists(path):
        sys.exit(f'no pick yet: press P on a head in the Character dialog ({path})')
    pick = tomllib.load(open(path, 'rb'))
    donor = int(pick['donor'])
    if str(donor) not in load_donors()['heads']: sys.exit(f'head {donor} has no entry in donors.json')
    print(f'picked: donor head {donor} ("{pick.get("name", "")}")')
    stem = os.path.splitext(os.path.basename(a.photo))[0]
    faces_toml = os.path.join(a.install[0], 'faces.toml')
    faces = tomllib.load(open(faces_toml, 'rb')).get('face', []) if os.path.exists(faces_toml) else []
    if a.slot is None:
        tries = [i for i, f in enumerate(faces) if str(f.get('name', '')).startswith('Try ')]
        a.slot = tries[0] if tries else len(faces)
        if a.slot >= 18: sys.exit('all 18 face slots are taken: give --slot N to replace one')
    if a.name is None: a.name = stem
    if a.out is None: a.out = os.path.join(HERE, 'out', stem + '.png')
    print(f'face slot {a.slot} (head {74 + a.slot}), name "{a.name}", texture {a.out}')
    a.donor = donor
    cmd_make(a)
    os.remove(path)
    # The tries ("Try N: head H" in faces.toml), now that one is kept.
    faces = tomllib.load(open(os.path.join(a.install[0], 'faces.toml'), 'rb')).get('face', [])
    tries = [i for i, f in enumerate(faces) if str(f.get('name', '')).startswith('Try ') and i != a.slot]
    if tries and not a.keep_tries:
        a.slots = f'{min(tries)}-{max(tries)}' if tries == list(range(min(tries), max(tries) + 1)) else None
        if a.slots:
            cmd_clear(a)
        else:
            for i in tries:
                a.slots = str(i)
                cmd_clear(a)


def main():
    repo = os.path.dirname(os.path.dirname(HERE))
    ap = argparse.ArgumentParser(description='Make a photo face for a donor head.')
    sub = ap.add_subparsers(dest='cmd', required=True)
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument('--unpack', default=os.path.join(os.path.dirname(os.path.dirname(repo)), 'pd-unpack'),
                        help='pdunpack output (tex\\tex_XXXX.bin, files\\file_XXXX.bin); default: pd-unpack beside '
                             'the folder of the clone (F:\\Workspace\\pd-unpack)')
    common.add_argument('--raw', default=os.path.join(repo, 'game', 'DataFiles', 'Textures.raw'),
                        help="the game's DataFiles\\Textures.raw (default: the clone's game folder)")
    common.add_argument('--points', help='the 5 landmarks as x,y,x,y,... instead of finding them')
    common.add_argument('--auto', action='store_true', help="use the detector's points without the click window")
    fit = argparse.ArgumentParser(add_help=False)
    fit.add_argument('--skin', type=float, default=0.6, help="0-1: how far the photo's colours move to the donor's (0.6)")
    fit.add_argument('--feather', type=float, default=0.25, help='the mask edge softness, in eye distances (0.25)')
    made = argparse.ArgumentParser(add_help=False)
    made.add_argument('--warp', choices=('dense', 'five'), default='dense',
                      help='dense: ~150 detector points (needs Blender the first time per donor); five: the 5 landmarks')
    made.add_argument('--preview', action='store_true', help='render the donor head wearing the face (Blender)')
    made.add_argument('--blender', help='blender.exe (default: on the PATH, else the usual install folder)')
    files = argparse.ArgumentParser(add_help=False)
    files.add_argument('--files', help='where face_files.py writes (default: beside the face texture)')
    files.add_argument('--install', action='append', default=[], help='an override folder to copy the files to')

    d = sub.add_parser('donor', parents=[common], help="click a donor head's landmarks")
    d.add_argument('head', type=int)

    m = sub.add_parser('make', parents=[common, fit, files, made], help='make a face texture from a photo')
    m.add_argument('photo')
    m.add_argument('--donor', type=int, default=17, help='the donor head number (donors.json; default 17)')
    m.add_argument('-o', '--out', required=True, help='the face texture PNG to write')
    m.add_argument('--slot', type=int, help='also make the game files of face slot N (face_files.py)')
    m.add_argument('--name', help='the face name in faces.toml')

    s = sub.add_parser('suggest', parents=[common, fit], help='rank the donors for a photo, with a sheet of the best')
    s.add_argument('photo')
    s.add_argument('--top', type=int, default=8, help='how many to list and show (8)')
    s.add_argument('-o', '--out', help='the sheet (default: tools\\faces\\out\\<photo>_suggest.png)')

    t = sub.add_parser('tryon', parents=[common, fit, files], help='install the best donors in spare slots to compare in game')
    t.add_argument('photo')
    t.add_argument('--count', type=int, default=6, help='how many tries (6), in the slots after the faces listed')
    t.add_argument('--slots', help='these slots instead (a range, e.g. 12-17): one try each')
    t.add_argument('--donors', help='these donor heads (comma separated) instead of the best ranked')

    k = sub.add_parser('keep', parents=[common, fit, files, made],
                       help='make the face on the donor picked in the game (P), then clear the tries')
    k.add_argument('photo')
    k.add_argument('-o', '--out', help='the face texture PNG to write (default: tools\\faces\\out\\<photo>.png)')
    k.add_argument('--slot', type=int,
                   help='the face slot (default: the first "Try" slot, else the one after the faces listed)')
    k.add_argument('--name', help='the face name in faces.toml (default: the photo file name)')
    k.add_argument('--keep-tries', action='store_true', help='leave the "Try" slots installed')

    c = sub.add_parser('clear', help='take face slots out of override folders (files and faces.toml)')
    c.add_argument('slots', help='a slot or a range, e.g. 12-17')
    c.add_argument('--install', action='append', default=[], required=True, help='the override folder')
    a = ap.parse_args()
    if a.cmd == 'keep' and not a.install:  # the clone's own override folder (the test copies' assets)
        a.install = [os.path.join(repo, 'game', 'DataFiles', 'override')]
    {'donor': cmd_donor, 'make': cmd_make, 'suggest': cmd_suggest, 'tryon': cmd_tryon, 'keep': cmd_keep,
     'clear': cmd_clear}[a.cmd](a)


if __name__ == '__main__':
    main()
