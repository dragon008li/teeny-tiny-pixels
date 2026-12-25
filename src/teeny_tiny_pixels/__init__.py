from collections.abc import Iterable, Sequence
from dataclasses import dataclass
from numbers import Integral, Real
from typing import Literal

import numpy as np
from numpy.typing import NDArray
from PIL import Image, ImageOps

from ._color import parse_palette
from ._native import convert

__all__ = ["PixelGrid", "pixelate"]


def _positive(value, name):
    if isinstance(value, bool) or not isinstance(value, Integral) or value < 1:
        raise ValueError(f"{name} must be a positive integer")
    return int(value)


def _dimensions(size, source):
    if isinstance(size, tuple) and len(size) == 2:
        width, height = (_positive(n, "size") for n in size)
    else:
        longest = _positive(size, "size")
        longest_input = max(source)
        width, height = (
            max(1, (longest * n + longest_input // 2) // longest_input) for n in source
        )
    if width * height > 65536:
        raise ValueError("the output grid can contain at most 65,536 pixels")
    return width, height


def _source(image):
    if isinstance(image, Image.Image):
        return ImageOps.exif_transpose(image)
    if (
        isinstance(image, np.ndarray)
        and image.dtype == np.uint8
        and (image.ndim == 2 or (image.ndim == 3 and image.shape[2] in (3, 4)))
        and min(image.shape[:2]) > 0
    ):
        return Image.fromarray(image)
    raise ValueError("use a Pillow image or a nonempty uint8 grayscale, RGB or RGBA array")


@dataclass(frozen=True, eq=False)
class PixelGrid:
    """Used #RRGGBB colors and a row-major index grid. A value of -1 is transparent."""

    palette: tuple[str, ...]
    indices: NDArray[np.int32]

    def to_image(self, scale: int = 1) -> Image.Image:
        """Render the grid as a Pillow image using integer nearest-neighbor magnification."""
        scale = _positive(scale, "scale")
        height, width = self.indices.shape
        if width * height * scale * scale > 33554432:
            raise ValueError("the scaled preview would exceed 32 megapixels")
        rgb = [list(bytes.fromhex(color[1:])) for color in self.palette]
        if (self.indices < 0).any():
            rgb = [[*color, 255] for color in rgb] + [[0, 0, 0, 0]]
        result = Image.fromarray(np.asarray(rgb, dtype=np.uint8)[self.indices])
        if scale == 1:
            return result
        return result.resize((width * scale, height * scale), Image.Resampling.NEAREST)

    def to_dict(self) -> dict:
        """Return a JSON-ready object with the unscaled dimensions, palette and indices."""
        height, width = self.indices.shape
        return {
            "width": width,
            "height": height,
            "palette": list(self.palette),
            "indices": self.indices.tolist(),
        }


def pixelate(
    image: Image.Image | NDArray[np.uint8],
    size: int | tuple[int, int] = 32,
    *,
    colors: int | Literal["auto"] | None = None,
    palette: Iterable[str | Sequence[int]] | None = None,
    detail: float = 1.0,
    lines: bool = False,
) -> PixelGrid:
    """Reduce an sRGB image to a small pixel grid.

    An integer sets the longest side, a (width, height) pair sets both dimensions.
    Supply #RRGGBB strings or RGB triples to restrict colors to a fixed palette.
    Without a palette, use colors="auto" to estimate the count from visible colors
    and resolution, an integer for a maximum, or None for unrestricted RGB.
    Detail ranges from 0 (area averages) to 1 (full feature enhancement).
    Set lines=True for extra protection of thin, continuous, high-contrast strokes.
    """
    if isinstance(detail, bool) or not isinstance(detail, Real) or not 0 <= detail <= 1:
        raise ValueError("detail must be between 0 and 1")
    if not isinstance(lines, bool):
        raise TypeError("lines must be a boolean")
    if isinstance(colors, str) and colors == "auto":
        if palette is not None:
            raise ValueError('colors="auto" cannot be combined with a fixed palette')
    elif colors is not None:
        colors = _positive(colors, "colors")
        if palette is None and colors > 256:
            raise ValueError("an adaptive palette supports at most 256 colors")
    candidates = None if palette is None else parse_palette(palette)
    source = _source(image)
    if min(source.size) < 1:
        raise ValueError("image cannot be empty")
    width, height = _dimensions(size, source.size)
    if source.mode != "RGBA":
        source = source.convert("RGBA")
    used, grid = convert(
        np.asarray(source), width, height, colors, candidates, float(detail), lines
    )
    return PixelGrid(tuple("#" + color.tobytes().hex().upper() for color in used), grid)
