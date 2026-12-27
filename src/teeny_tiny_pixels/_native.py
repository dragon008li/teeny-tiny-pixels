import ctypes as c
import sys
from pathlib import Path

import numpy as np

_SUFFIX = {"win32": ".dll", "darwin": ".dylib"}.get(sys.platform, ".so")
_core = c.CDLL(str(Path(__file__).with_name("teeny_tiny_pixels" + _SUFFIX)))
_core.ttp_abi_version.argtypes = []
_core.ttp_abi_version.restype = c.c_int
if _core.ttp_abi_version() != 2:
    raise ImportError("Teeny Tiny Pixels requires native ABI version 2")

_rgba = np.ctypeslib.ndpointer(dtype=np.uint8, ndim=3, flags=("C_CONTIGUOUS", "ALIGNED"))
_core.ttp_pixelate_rgba.restype = c.c_int
_core.ttp_pixelate_rgba.argtypes = [
    _rgba,
    c.c_int,
    c.c_int,
    c.c_int,
    c.c_int,
    c.c_int,
    _rgba,
]


def convert(rgba, width, height, remove_background):
    rows, cols, channels = rgba.shape
    if channels != 4:
        raise ValueError("expected RGBA bytes")
    output = np.empty((height, width, 4), dtype=np.uint8)
    if _core.ttp_pixelate_rgba(rgba, cols, rows, width, height, remove_background, output) != 1:
        raise RuntimeError("Teeny Tiny Pixels could not render this image")
    return output
