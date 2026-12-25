import ctypes as c
import sys
from pathlib import Path

import numpy as np

_SUFFIX = {"win32": ".dll", "darwin": ".dylib"}.get(sys.platform, ".so")
_core = c.CDLL(str(Path(__file__).with_name("teeny_tiny_pixels" + _SUFFIX)))
_core.ttp_abi_version.argtypes = []
_core.ttp_abi_version.restype = c.c_int
if _core.ttp_abi_version() != 1:
    raise ImportError("Teeny Tiny Pixels native ABI mismatch")

_u8 = np.ctypeslib.ndpointer(dtype=np.uint8, flags=("C_CONTIGUOUS", "ALIGNED"))
_i32 = np.ctypeslib.ndpointer(dtype=np.int32, flags=("C_CONTIGUOUS", "ALIGNED"))
_core.ttp_pixelate_rgba.restype = c.c_int
_core.ttp_pixelate_rgba.argtypes = [
    _u8,
    c.c_int,
    c.c_int,
    c.c_int,
    c.c_int,
    _u8,
    c.c_int,
    c.c_int,
    c.c_float,
    c.c_int,
    _u8,
    _i32,
]


def convert(rgba, width, height, colors, palette, detail, lines):
    rows, cols, channels = rgba.shape
    if channels != 4 or rgba.dtype != np.uint8:
        raise ValueError("expected RGBA bytes")
    if palette is None:
        palette = np.empty((0, 3), np.uint8)
    if palette.ndim != 2 or palette.shape[1] != 3:
        raise ValueError("expected RGB triples")
    if colors == "auto":
        cap = -1
    elif colors and len(palette):
        cap = min(colors, len(palette))
    else:
        cap = colors or 0
    rgb = np.empty((width * height, 3), np.uint8)
    labels = np.empty((height, width), np.int32)
    used = _core.ttp_pixelate_rgba(
        np.ascontiguousarray(rgba),
        cols,
        rows,
        width,
        height,
        np.ascontiguousarray(palette),
        len(palette),
        cap,
        detail,
        lines,
        rgb,
        labels,
    )
    if used < 0:
        raise ValueError("invalid image dimensions, palette or sampling settings")
    return rgb[:used], labels
