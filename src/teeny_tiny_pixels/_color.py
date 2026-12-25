import re

import numpy as np


def parse_palette(palette):
    if isinstance(palette, (str, bytes)):
        raise TypeError("palette must be a sequence of colors")
    entries = []
    for color in palette:
        if isinstance(color, str) and re.fullmatch(r"#[0-9a-fA-F]{6}", color):
            color = list(bytes.fromhex(color[1:]))
        triple = np.asarray(color)
        if (
            triple.shape != (3,)
            or triple.dtype.kind not in "iu"
            or ((triple < 0).any() or (triple > 255).any())
        ):
            raise ValueError("each color must be #RRGGBB or three integers in 0..255")
        entries.append(tuple(map(int, triple)))
    if not entries:
        raise ValueError("palette cannot be empty")
    distinct = list(dict.fromkeys(entries))
    if len(distinct) > 1024:
        raise ValueError("a fixed palette supports at most 1,024 distinct colors")
    return np.asarray(distinct, dtype=np.uint8)
