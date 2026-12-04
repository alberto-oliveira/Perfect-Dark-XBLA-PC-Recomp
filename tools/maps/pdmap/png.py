"""A tiny PNG reader/writer (8-bit RGB/RGBA, no interlace), so the tools need
nothing beyond Python's standard library. Images are (width, height, rows),
rows = list of bytearrays of width * 3 (RGB)."""
import struct
import zlib


def write(path, width, height, rows):
    raw = b"".join(b"\x00" + bytes(r) for r in rows)

    def chunk(kind, data):
        c = kind + data
        return struct.pack(">I", len(data)) + c + struct.pack(">I", zlib.crc32(c) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 6)))
        f.write(chunk(b"IEND", b""))


def read(path):
    """-> (width, height, rows of RGB bytes)."""
    data = open(path, "rb").read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    o = 8
    idat = b""
    while o < len(data):
        n = struct.unpack(">I", data[o:o + 4])[0]
        kind = data[o + 4:o + 8]
        body = data[o + 8:o + 8 + n]
        if kind == b"IHDR":
            w, h, depth, ctype = struct.unpack(">IIBB", body[:10])
        elif kind == b"IDAT":
            idat += body
        o += 12 + n
    assert depth == 8 and ctype in (2, 6), (depth, ctype)
    bpp = 3 if ctype == 2 else 4
    raw = zlib.decompress(idat)
    stride = w * bpp
    rows = []
    prev = bytearray(stride)
    o = 0
    for _ in range(h):
        f = raw[o]
        line = bytearray(raw[o + 1:o + 1 + stride])
        o += 1 + stride
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1: line[i] = (line[i] + a) & 0xFF
            elif f == 2: line[i] = (line[i] + b) & 0xFF
            elif f == 3: line[i] = (line[i] + (a + b) // 2) & 0xFF
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 0xFF
        prev = line
        if bpp == 4:
            line = bytearray(b for i in range(0, stride, 4) for b in line[i:i + 3])
        rows.append(line)
    return w, h, rows


class Canvas:
    """An RGB image to draw on (previews, contact sheets)."""

    def __init__(self, w, h, bg=(24, 24, 28)):
        self.w, self.h = w, h
        self.rows = [bytearray(bytes(bg) * w) for _ in range(h)]

    def px(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.rows[y][x * 3:x * 3 + 3] = bytes(c)

    def rect(self, x0, y0, x1, y1, c):
        for y in range(max(0, y0), min(self.h, y1)):
            for x in range(max(0, x0), min(self.w, x1)):
                self.rows[y][x * 3:x * 3 + 3] = bytes(c)

    def line(self, x0, y0, x1, y1, c):
        n = max(abs(x1 - x0), abs(y1 - y0), 1)
        for i in range(n + 1):
            self.px(round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n), c)

    def blit(self, img, x0, y0, size):
        """Paste an image scaled (nearest) into a size x size square."""
        w, h, rows = img
        for y in range(size):
            src = rows[y * h // size]
            for x in range(size):
                sx = x * w // size
                self.px(x0 + x, y0 + y, src[sx * 3:sx * 3 + 3])

    def text(self, x, y, s, c=(255, 255, 255)):
        """Hex digits only (a 3x5 font), for labels."""
        for i, ch in enumerate(s.upper()):
            bits = _FONT.get(ch)
            if not bits:
                continue
            for row in range(5):
                for col in range(3):
                    if bits[row] >> (2 - col) & 1:
                        self.rect(x + i * 8 + col * 2, y + row * 2, x + i * 8 + col * 2 + 2, y + row * 2 + 2, c)

    def save(self, path):
        write(path, self.w, self.h, self.rows)


_FONT = {
    "0": [7, 5, 5, 5, 7], "1": [2, 6, 2, 2, 7], "2": [7, 1, 7, 4, 7], "3": [7, 1, 7, 1, 7], "4": [5, 5, 7, 1, 1],
    "5": [7, 4, 7, 1, 7], "6": [7, 4, 7, 5, 7], "7": [7, 1, 1, 1, 1], "8": [7, 5, 7, 5, 7], "9": [7, 5, 7, 1, 7],
    "A": [7, 5, 7, 5, 5], "B": [6, 5, 6, 5, 6], "C": [7, 4, 4, 4, 7], "D": [6, 5, 5, 5, 6], "E": [7, 4, 7, 4, 7],
    "F": [7, 4, 7, 4, 4], "X": [5, 5, 2, 5, 5], "S": [7, 4, 7, 1, 7], "P": [7, 5, 7, 4, 4], "-": [0, 0, 7, 0, 0],
}
