# The Plasma Rifle's visor on a screenshot of the game, whose own screenshots leave it out.
#
#   python visor_preview.py <shapes.txt> <screenshot.png> <out.png> [--size 1280x720]
#
# shapes.txt is what src/pd_plasma_visor.h (Dump) writes: one shape a line. Needs Pillow.
import argparse

from PIL import Image, ImageDraw, ImageFont

LINE, CLOSED, FILL, SHADE, TEXT = range(5)
OVER = 2            # drawn at twice the size, then shrunk: smooth edges


def over(picture, colour, paint):
    """Lays one shape of one colour on the picture, as strong as its alpha."""
    mask = Image.new('L', picture.size, 0)
    paint(ImageDraw.Draw(mask), int(round(255 * min(1.0, colour[3]))))
    box = mask.getbbox()
    if box: picture.paste(Image.new('RGB', (box[2] - box[0], box[3] - box[1]), tuple(int(255 * c) for c in colour[:3])), box[:2], mask.crop(box))


def main():
    p = argparse.ArgumentParser()
    p.add_argument('shapes'), p.add_argument('screenshot'), p.add_argument('out')
    p.add_argument('--size', default='1280x720')
    a = p.parse_args()
    w, h = (int(v) for v in a.size.split('x'))
    picture = Image.open(a.screenshot).convert('RGB').resize((w * OVER, h * OVER))
    half = h * OVER / 2
    place = lambda q: (w * OVER / 2 + q[0] * half, half + q[1] * half)
    shades = Image.new('RGBA', picture.size, (0, 0, 0, 0))      # the glass and the edges: flat pieces that don't overlap
    done = False
    for line in open(a.shapes, encoding='utf-8'):
        head, _, text = line.rstrip('\n').partition(' |')
        kind, wide, align, colour, *points = head.split(' ')
        kind, wide, align = int(kind), float(wide) * half, float(align)
        colour = tuple(float(c) for c in colour.split(','))
        points = [tuple(float(v) for v in q.split(',')) for q in points if q]
        at = [place(q) for q in points]
        if kind == SHADE:       # cut into strips across, from the first edge to the second
            q = points
            c = [v[2:] for v in q]
            for k in range(24):
                u, v = k / 24, (k + 1) / 24
                mix = lambda s, e, t: tuple(x + (y - x) * t for x, y in zip(s, e))
                # corners 0 and 3 (or 0 and 1) are equally strong; the strength changes towards the others
                ends = ((0, 1), (3, 2)) if c[0][3] == c[3][3] else ((0, 3), (1, 2))
                (s0, e0), (s1, e1) = ends
                quad = [mix(at[s0], at[e0], u), mix(at[s0], at[e0], v), mix(at[s1], at[e1], v), mix(at[s1], at[e1], u)]
                tone = mix(c[s0], c[e0], (u + v) / 2)
                piece = tuple(int(255 * t) for t in tone)
                # The edges lie over the glass: each piece is blended with what is there already.
                box = (int(min(q[0] for q in quad)), int(min(q[1] for q in quad)), int(max(q[0] for q in quad)) + 1, int(max(q[1] for q in quad)) + 1)
                box = (max(0, box[0]), max(0, box[1]), min(shades.width, box[2]), min(shades.height, box[3]))
                if box[2] <= box[0] or box[3] <= box[1]: continue
                layer = Image.new('RGBA', (box[2] - box[0], box[3] - box[1]), (0, 0, 0, 0))
                ImageDraw.Draw(layer).polygon([(q[0] - box[0], q[1] - box[1]) for q in quad], fill=piece)
                shades.alpha_composite(layer, box[:2])
            continue
        if not done: picture.paste(shades, (0, 0), shades); done = True
        if kind in (LINE, CLOSED): over(picture, colour, lambda d, v: d.line(at + at[:2] if kind == CLOSED else at, fill=v, width=max(1, round(wide)), joint='curve'))
        elif kind == FILL: over(picture, colour, lambda d, v: d.polygon(at, fill=v))
        elif kind == TEXT:
            font = ImageFont.truetype('arial.ttf', max(6, round(wide)))
            x = at[0][0] - font.getlength(text) * align
            over(picture, colour, lambda d, v: d.text((x, at[0][1]), text, font=font, fill=v))
    if not done: picture.paste(shades, (0, 0), shades)
    picture.resize((w, h), Image.LANCZOS).save(a.out)


if __name__ == '__main__':
    main()
