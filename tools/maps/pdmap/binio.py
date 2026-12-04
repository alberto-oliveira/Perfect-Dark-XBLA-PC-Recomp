"""Big-endian read/write helpers for PD's stage files.

All of PD's data files are big-endian (the N64 and the Xbox 360 are both
big-endian), so every multi-byte number goes through these helpers.
"""
import struct

_S16 = struct.Struct(">h")
_U16 = struct.Struct(">H")
_S32 = struct.Struct(">i")
_U32 = struct.Struct(">I")
_F32 = struct.Struct(">f")


def u8(b, o): return b[o]
def s8(b, o): return b[o] - 256 if b[o] >= 128 else b[o]
def u16(b, o): return _U16.unpack_from(b, o)[0]
def s16(b, o): return _S16.unpack_from(b, o)[0]
def u32(b, o): return _U32.unpack_from(b, o)[0]
def s32(b, o): return _S32.unpack_from(b, o)[0]
def f32(b, o): return _F32.unpack_from(b, o)[0]


def align(n, a):
    """Round n up to a multiple of a."""
    return (n + a - 1) // a * a


class Writer:
    """A growing byte buffer with big-endian writers and back-patching.

    Typical use: reserve a pointer with a placeholder, write the data it
    points at, then patch the placeholder with the data's offset.
    """

    def __init__(self):
        self.buf = bytearray()

    def tell(self):
        return len(self.buf)

    def u8(self, v): self.buf += bytes([v & 0xFF])
    def s8(self, v): self.buf += bytes([v & 0xFF])
    def u16(self, v): self.buf += _U16.pack(v & 0xFFFF)
    def s16(self, v): self.buf += _S16.pack(v)
    def u32(self, v): self.buf += _U32.pack(v & 0xFFFFFFFF)
    def s32(self, v): self.buf += _S32.pack(v)
    def f32(self, v): self.buf += _F32.pack(v)
    def raw(self, data): self.buf += data

    def pad_to(self, a):
        """Zero-pad up to a multiple of a."""
        self.buf += bytes(align(len(self.buf), a) - len(self.buf))

    def put_u32(self, at, v): _U32.pack_into(self.buf, at, v & 0xFFFFFFFF)
    def put_u16(self, at, v): _U16.pack_into(self.buf, at, v & 0xFFFF)

    def bytes(self):
        return bytes(self.buf)
