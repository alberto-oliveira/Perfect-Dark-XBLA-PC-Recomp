# Make a photo face (character customization, tools/faces/README.md).
#
# A face is a donor head whose face texture is replaced with a photo. This tool fits the
# photo onto the donor texture: you click 5 landmarks (left eye, right eye, the bottom of
# the nose, left and right mouth corner) on the photo (drag a box to zoom in first), and the photo is warped so they land on the same
# landmarks of the donor texture, its colours pulled towards the donor's skin, and blended
# in with a soft oval mask (the donor's hair, ears and neck stay). face_files.py then turns
# the result into the game files.
#
#   python tools/faces/make_face.py donor <head> --unpack F:\Workspace\pd-unpack --raw game\DataFiles\Textures.raw
#       Click the donor texture's 5 landmarks once per donor head; they go in donors.json.
#
#   python tools/faces/make_face.py make <photo> --donor <head> --unpack ... --raw ... -o <face.png>
#          [--points x,y,x,y,...] [--skin 0.6] [--slot N --name "Name" --install <override> ...]
#       Click the photo's 5 landmarks (or give them with --points) and write the face texture.
#       With --slot, face_files.py is run on it too (the game files, faces.toml, --install).
#
# Needs Pillow and numpy (pip install pillow numpy). Run it without python's -I flag: -I
# hides packages installed with pip --user. "Left" and "right" are as seen in the picture.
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

def click_points(image, title):
    """Shows `image` (a PIL image) and returns the 5 landmarks clicked on it, in image
    pixels. A click places the next point; dragging a box zooms in on it (the image is
    then shown bigger, for precise clicks), Escape zooms back out; right click takes the
    last point back; Enter accepts once all 5 are placed."""
    import tkinter as tk
    from PIL import ImageTk

    max_w, max_h = 900, 800  # the window's picture area
    root = tk.Tk()
    root.title(title)
    label = tk.Label(root, font=('Segoe UI', 12))
    label.pack()
    canvas = tk.Canvas(root, width=max_w, height=max_h, cursor='crosshair', highlightthickness=0)
    canvas.pack()
    points = []                                      # in image pixels
    view = [0.0, 0.0, float(image.width), float(image.height)]  # the shown part: x, y, w, h
    state = {'scale': 1.0, 'photo': None, 'drag': None, 'box': None}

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
        label.config(text=text + '   (drag a box: zoom in, Esc: zoom out, right click: undo)')

    def on_press(e):
        state['drag'] = (e.x, e.y)

    def on_motion(e):
        if not state['drag']: return
        x0, y0 = state['drag']
        if state['box']: canvas.delete(state['box'])
        state['box'] = canvas.create_rectangle(x0, y0, e.x, e.y, outline='yellow', dash=(4, 2))

    def on_release(e):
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


def thin_plate(src, dst):
    """A smooth map that takes each point of `src` exactly to the same point of `dst` and
    bends as little as possible in between (a thin-plate spline)."""
    s, d = np.asarray(src, float), np.asarray(dst, float)
    n = len(s)

    def kernel(r2):
        with np.errstate(divide='ignore', invalid='ignore'):
            return np.where(r2 > 0, r2 * np.log(r2) / 2, 0.0)  # r^2 log r

    K = kernel(((s[:, None, :] - s[None, :, :]) ** 2).sum(-1))
    P = np.hstack([np.ones((n, 1)), s])
    A = np.zeros((n + 3, n + 3))
    A[:n, :n], A[:n, n:], A[n:, :n] = K, P, P.T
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


# --- Commands ---------------------------------------------------------------------------

def cmd_donor(a):
    data = load_donors()
    d = data['heads'].get(str(a.head))
    if not d: sys.exit(f'head {a.head} has no entry in donors.json (add its n64, mesh and face_texture first)')
    img = donor_texture(d, a.unpack, a.raw)
    pts = parse_points(a.points) if a.points else click_points(img, f'Donor head {a.head}: click the 5 landmarks')
    d['points'] = [[round(x, 1), round(y, 1)] for x, y in pts]
    with open(DONORS, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, indent=2)
        f.write('\n')
    print(f'head {a.head}: landmarks saved in donors.json: {d["points"]}')


def cmd_make(a):
    d = load_donors()['heads'].get(str(a.donor))
    if not d: sys.exit(f'head {a.donor} has no entry in donors.json')
    if not d.get('points'): sys.exit(f'head {a.donor} has no landmarks yet: run "make_face.py donor {a.donor}" first')
    # Phone photos often keep their rotation in EXIF data: apply it, or the photo shows sideways.
    photo = ImageOps.exif_transpose(Image.open(a.photo)).convert('RGB')
    pts = parse_points(a.points) if a.points else click_points(photo, 'Photo: click the 5 landmarks')
    donor_img = donor_texture(d, a.unpack, a.raw)
    face = make_face(photo, pts, donor_img, d['points'], a.skin, a.feather)
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    stem, _ = os.path.splitext(a.out)
    face.save(stem + '_upright.png')  # to look at; the game gets the flipped one
    face.transpose(Image.FLIP_TOP_BOTTOM).save(a.out)
    print(f'face texture written: {a.out} (upright preview beside it)')
    print('photo points:', ','.join(f'{x:.0f},{y:.0f}' for x, y in pts))
    if a.slot is None: return
    cmd = [sys.executable, '-I', os.path.join(HERE, 'face_files.py'), str(a.slot), a.out, '--donor', str(a.donor),
           '--unpack', a.unpack, '--raw', a.raw, '-o', a.files or os.path.dirname(os.path.abspath(a.out))]
    if a.name: cmd += ['--name', a.name]
    for folder in a.install: cmd += ['--install', folder]
    subprocess.check_call(cmd)


def main():
    ap = argparse.ArgumentParser(description='Make a photo face for a donor head.')
    sub = ap.add_subparsers(dest='cmd', required=True)
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument('--unpack', required=True, help='pdunpack output (tex\\tex_XXXX.bin, files\\file_XXXX.bin)')
    common.add_argument('--raw', required=True, help="the game's DataFiles\\Textures.raw")
    common.add_argument('--points', help='the 5 landmarks as x,y,x,y,... instead of clicking them')

    d = sub.add_parser('donor', parents=[common], help="click a donor head's landmarks (once per donor)")
    d.add_argument('head', type=int)

    m = sub.add_parser('make', parents=[common], help='make a face texture from a photo')
    m.add_argument('photo')
    m.add_argument('--donor', type=int, default=17, help='the donor head number (donors.json; default 17)')
    m.add_argument('-o', '--out', required=True, help='the face texture PNG to write')
    m.add_argument('--skin', type=float, default=0.6, help="0-1: how far the photo's colours move to the donor's (0.6)")
    m.add_argument('--feather', type=float, default=0.25, help='the mask edge softness, in eye distances (0.25)')
    m.add_argument('--slot', type=int, help='also make the game files of face slot N (face_files.py)')
    m.add_argument('--name', help='the face name in faces.toml')
    m.add_argument('--files', help='where face_files.py writes (default: beside --out)')
    m.add_argument('--install', action='append', default=[], help='an override folder to copy the files to')
    a = ap.parse_args()
    cmd_donor(a) if a.cmd == 'donor' else cmd_make(a)


if __name__ == '__main__':
    main()
