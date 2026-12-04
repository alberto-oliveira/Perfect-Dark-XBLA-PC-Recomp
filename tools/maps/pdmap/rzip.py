"""Rare's "1173" compression: bytes 11 73, a 3-byte inflated size, then a raw
DEFLATE stream (N64 lib/rzip.s; the decomp's tools/rarezip makes it with
gzip --best minus gzip's header and trailer).

The engine inflates a bg block only when it starts with 11 73, else copies it
as is (bg_inflate), so our writer never needs to compress. Some vanilla XBLA
bg files still have compressed parts, so the reader must inflate them.
"""
import zlib

MAGIC = b"\x11\x73"


def is_rzip(data):
    return data[:2] == MAGIC


def inflate(data):
    size = (data[2] << 16) | (data[3] << 8) | data[4]
    out = zlib.decompressobj(-15).decompress(data[5:])
    if len(out) < size:
        raise ValueError(f"rzip: inflated {len(out)} bytes, expected {size}")
    return out[:size]


def deflate(data):
    """Compress (only needed if a stage ever outgrows memory raw)."""
    c = zlib.compressobj(9, zlib.DEFLATED, -15)
    body = c.compress(data) + c.flush()
    n = len(data)
    return MAGIC + bytes([(n >> 16) & 0xFF, (n >> 8) & 0xFF, n & 0xFF]) + body
