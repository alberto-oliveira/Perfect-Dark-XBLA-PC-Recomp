"""What a stage file draws, as numpy arrays: for the viewer, the checks and the measures.

Everything here is read back from the finished bg file (not from the map script), so it is
what the game gets: the same pieces, texture coordinates and baked colours.
"""
import numpy as np

from . import materials as materials_mod
from .bg import BgFile
from .build import is_xlu


class Drawn:
    """One row per triangle:
      P   corners in world units          (n, 3 corners, xyz)
      UV  texture coordinates in repeats  (n, 3 corners, st): 0..1 is the picture once
      C   baked colours 0-255             (n, 3 corners, rgba)
      T   texture number, R  room number, X  True = see-through (the second list)"""

    def __init__(self, bg, mats=None):
        mats = mats if mats is not None else materials_mod.load()
        if not isinstance(bg, BgFile):
            bg = BgFile.parse(bg)
        P, UV, C, T, R = [], [], [], [], []
        for r, gfx in bg.room_gfx.items():
            px, py, pz = bg.bg_pos(r)
            for tri, tex in gfx.triangles(with_tex=True):
                if tex is None:
                    continue
                w, h = (mats[tex]["n64"] if tex in mats else None) or (32, 32)
                # a vertex: x, y, z, flag, colour index, s, t (1/32 texels), rgba
                P.append([(v[0] + px, v[1] + py, v[2] + pz) for v in tri])
                UV.append([(v[5] / 32 / (w or 32), v[6] / 32 / (h or 32)) for v in tri])
                C.append([((v[7] >> 24) & 255, (v[7] >> 16) & 255, (v[7] >> 8) & 255, v[7] & 255) for v in tri])
                T.append(tex)
                R.append(r)
        self.P = np.array(P, dtype=np.float64).reshape(-1, 3, 3)
        self.UV = np.array(UV, dtype=np.float64).reshape(-1, 3, 2)
        self.C = np.array(C, dtype=np.uint8).reshape(-1, 3, 4)
        self.T = np.array(T, dtype=int)
        self.R = np.array(R, dtype=int)
        xlu = {t: is_xlu(t, mats) for t in set(T)}
        self.X = np.array([xlu[t] for t in T], dtype=bool)

    def __len__(self):
        return len(self.T)

    def normals(self):
        """(unit normals, areas) per triangle; a sliver's normal is (0, 0, 0)."""
        n = np.cross(self.P[:, 1] - self.P[:, 0], self.P[:, 2] - self.P[:, 0])
        length = np.linalg.norm(n, axis=1)
        return n / np.where(length > 1e-6, length, 1.0)[:, None] * (length > 1e-6)[:, None], length / 2
