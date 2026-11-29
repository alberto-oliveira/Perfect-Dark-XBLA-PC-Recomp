# Recolour a texture PNG by hue (for custom weapon skins, e.g. the Carom LX's white-and-blue
# Mauler). Works in HSV, so shading, scratches and wear stay; alpha is kept.
#
#   python -I recolour.py <in.png> <out.png> --skin   (metal -> near-white, green -> blue)
#   python -I recolour.py <in.png> <out.png> --flash  (green muzzle flash -> red)
#   python -I recolour.py <in.png> <out.png> --slow   (the Slow Gun's DY357 Magnum: grey metal ->
#            deep violet, the dark grip -> violet-black, warm parts (the wood inlay, brass
#            rounds) -> acid green)
#   python -I recolour.py <in.png> <out.png> --chameleon   (the Chameleon's silenced Falcon 2: every
#            part becomes green-to-teal scales, darker at each scale's edge, about one scale in
#            nine orange; the shading and wear of the original stay in the brightness)
#   --green-rect X0 Y0 X1 Y1 (with --slow): the lit pixels (brightness above 0.25) inside that
#            rectangle of the image become acid green too (the Magnum's grip panels are grey in
#            the texture, so no colour rule finds them)
#   options: --details-hue 215 (degrees, the colour green parts become), --white 0.55 (how
#            light the metal gets: brightness = white + (1 - white) * old brightness),
#            --flash-hue 0, --flash-from 50 170 (the hues, degrees, a flash's colour has: the
#            Mauler's green; the Magnum's orange flash is about 0-80)
#
# "Green" = hue 50-140 degrees (the Mauler's details are yellow-green, ~75-90; its dirt is teal, ~165), saturation above 0.3 and brightness above 0.12 (darker
# greenish pixels are dirt in the metal, not details). Metal = everything else that
# is not pure black (the empty parts of an atlas stay as they are).
import colorsys, math, os, struct, sys, zlib

def read_png(path):
    # texpack.py runs main() on import, so take its PNG reader by reading its source.
    path_texpack = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'texpack.py')
    src = open(path_texpack, encoding='utf-8').read()
    ns = {'__file__': path_texpack, '__name__': 'texpack_lib'}
    exec(compile(src.replace('\nmain()\n', '\n'), 'texpack.py', 'exec'), ns)
    return ns['read_png'](path)


def write_png(path, w, h, rgba):
    raw = b''.join(b'\0' + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))
    ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xFFFFFFFF)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
                           ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b''))


def is_green(h, s, v=1.0): return 50 / 360 <= h <= 140 / 360 and s > 0.3 and v > 0.12


def skin(r, g, b, details_hue, white):
    h, s, v = colorsys.rgb_to_hsv(r, g, b)
    if is_green(h, s, v):
        # The details: same saturation and brightness, a blue hue (a little brighter, as
        # blue reads darker than green).
        return colorsys.hsv_to_rgb(details_hue, s, min(1.0, v * 1.15))
    if v < 0.006:
        return r, g, b  # the atlas's empty background (pure black)
    # The metal: much lighter, and one cool grey hue whatever it was (pale greenish edge
    # pixels would otherwise leave an olive fringe around the details).
    return colorsys.hsv_to_rgb(210 / 360, 0.06, white + (1.0 - white) * v)


def flash(r, g, b, flash_hue, lo=50 / 360, hi=170 / 360):
    h, s, v = colorsys.rgb_to_hsv(r, g, b)
    if lo <= h <= hi and s > 0.05:
        return colorsys.hsv_to_rgb(flash_hue, s, v)
    return r, g, b


def slow(r, g, b):
    h, s, v = colorsys.rgb_to_hsv(r, g, b)
    if v < 0.006:
        return r, g, b  # the atlas's empty background (pure black)
    if 10 / 360 <= h <= 60 / 360 and s > 0.2:
        # Warm parts (wood, brass): acid green, brighter, so they read as the gun's "toxic" bits.
        return colorsys.hsv_to_rgb(95 / 360, 0.85, min(1.0, v * 1.3 + 0.15))
    # Metal and the grip: one violet hue, saturated more where the metal is light, so the
    # shading and wear stay; the darkest parts become violet-black.
    return colorsys.hsv_to_rgb(275 / 360, 0.35 + 0.3 * v, v * 0.85)


CHAM_SCALE = 10  # a scale's size in texels (rows offset by half a scale)


def chameleon(x, y, r, g, b):
    """The Chameleon: depends on where the texel is (the scales), so not cached by colour."""
    h, s, v = colorsys.rgb_to_hsv(r, g, b)
    if v < 0.006:
        return r, g, b  # the atlas's empty background (pure black)
    row = y // CHAM_SCALE
    cx = (x + (CHAM_SCALE // 2 if row % 2 else 0)) // CHAM_SCALE
    # where in its scale the texel is: 0 at the centre, about 1 at the edge
    fx = ((x + (CHAM_SCALE // 2 if row % 2 else 0)) % CHAM_SCALE + 0.5) / CHAM_SCALE - 0.5
    fy = (y % CHAM_SCALE + 0.5) / CHAM_SCALE - 0.5
    edge = min(1.0, (fx * fx + fy * fy) * 4.0)
    shade = 1.0 - 0.35 * edge * edge
    light = (0.22 + 0.78 * v) * shade
    if ((cx * 7919 + row * 104729) ^ (cx * row)) % 9 == 0:   # about one scale in nine: orange
        return colorsys.hsv_to_rgb(28 / 360, 0.85, min(1.0, light * 1.15 + 0.05))
    hue = 150 + 25 * math.sin(x * 0.03) * math.cos(y * 0.025)  # green (125) to teal (175)
    return colorsys.hsv_to_rgb(hue / 360, 0.55 + 0.25 * (1.0 - v), light)


def fill_specks(img, w, h):
    """Pure-black pixels inside a part (DXT1's black "transparent" texels: invisible on the
    old dark metal, specks on light metal) take the average of their non-black neighbours,
    when at least 3 of the 8 are non-black (the atlas's empty background stays black;
    a part's border may grow by a pixel, which only helps texture filtering)."""
    black = lambda o: img[o] < 2 and img[o + 1] < 2 and img[o + 2] < 2
    fixes = []
    for y in range(1, h - 1):
        for x in range(1, w - 1):
            o = (y * w + x) * 4
            if not black(o): continue
            near = [((y + dy) * w + x + dx) * 4 for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dx or dy]
            lit = [n for n in near if not black(n)]
            if len(lit) >= 3:
                fixes.append((o, [sum(img[n + c] for n in lit) // len(lit) for c in range(3)]))
    for o, rgb in fixes:
        img[o:o + 3] = bytes(rgb)
    return len(fixes)


def main():
    a = sys.argv[1:]
    src, dst = a[0], a[1]
    opt = lambda name, default: float(a[a.index(name) + 1]) if name in a else default
    w, h, rgba = read_png(src)
    out = bytearray(rgba)
    cache = {}
    details_hue, white, flash_hue = opt('--details-hue', 215) / 360, opt('--white', 0.55), opt('--flash-hue', 0) / 360
    rect = [int(a[a.index('--green-rect') + 1 + k]) for k in range(4)] if '--green-rect' in a else None
    if '--chameleon' in a:
        for i in range(0, len(rgba), 4):
            r, g, b = (c / 255 for c in rgba[i:i + 3])
            nr, ng, nb = chameleon((i // 4) % w, (i // 4) // w, r, g, b)
            out[i:i + 3] = bytes(int(round(max(0.0, min(1.0, c)) * 255)) for c in (nr, ng, nb))
        fill_specks(out, w, h)
        write_png(dst, w, h, bytes(out))
        print(f'{src} -> {dst} ({w}x{h}, chameleon scales)')
        return
    for i in range(0, len(rgba), 4):
        if rect:
            px, py_ = (i // 4) % w, (i // 4) // w
            if rect[0] <= px <= rect[2] and rect[1] <= py_ <= rect[3]:
                r, g, b = (c / 255 for c in rgba[i:i + 3])
                v = max(r, g, b)
                if v > 0.25:
                    out[i:i + 3] = bytes(int(round(c * 255)) for c in colorsys.hsv_to_rgb(95 / 360, 0.8, min(1.0, v * 1.1)))
                    continue
        key = rgba[i:i + 3]
        if key not in cache:
            r, g, b = (c / 255 for c in key)
            if '--skin' in a:
                nr, ng, nb = skin(r, g, b, details_hue, white)
            elif '--slow' in a:
                nr, ng, nb = slow(r, g, b)
            else:
                lo, hi = ((float(a[a.index('--flash-from') + 1]), float(a[a.index('--flash-from') + 2]))
                          if '--flash-from' in a else (50.0, 170.0))
                nr, ng, nb = flash(r, g, b, flash_hue, lo / 360, hi / 360)
            cache[key] = bytes(int(round(max(0.0, min(1.0, c)) * 255)) for c in (nr, ng, nb))
        out[i:i + 3] = cache[key]
    if '--skin' in a:
        fill_specks(out, w, h)
        fill_specks(out, w, h)  # a second pass for specks two pixels wide
    write_png(dst, w, h, bytes(out))
    print(f'{src} -> {dst} ({w}x{h}, {len(cache)} distinct colours)')


if __name__ == '__main__':
    main()
