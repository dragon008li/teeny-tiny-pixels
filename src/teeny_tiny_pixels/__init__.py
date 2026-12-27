from dataclasses import dataclass
from numbers import Integral

import numpy as np
from numpy.typing import NDArray
from PIL import Image, ImageOps

from ._native import convert

__all__ = ["PixelGrid", "pixelate"]


def _dimensions(size):
    axes = size if isinstance(size, tuple) else (size, size)
    if len(axes) != 2 or any(
        isinstance(n, bool) or not isinstance(n, Integral) or not 1 <= n <= 160 for n in axes
    ):
        raise ValueError("size must be an integer or a (width, height) pair in 1..160")
    return int(axes[0]), int(axes[1])


def _source(image):
    if isinstance(image, Image.Image):
        width, height = image.size
    elif (
        isinstance(image, np.ndarray)
        and image.dtype == np.uint8
        and (image.ndim == 2 or (image.ndim == 3 and image.shape[2] in (3, 4)))
    ):
        height, width = image.shape[:2]
    else:
        raise ValueError("use a Pillow image or a uint8 grayscale, RGB or RGBA array")
    if min(width, height) < 1:
        raise ValueError("image cannot be empty")
    if max(width, height) > 16_384 or width * height > 32_000_000:
        raise ValueError("input is limited to 16,384 pixels per side and 32,000,000 pixels total")
    if isinstance(image, np.ndarray):
        if image.ndim == 3 and image.shape[2] == 4:
            return np.ascontiguousarray(image)
        rgba = np.empty((height, width, 4), np.uint8)
        rgba[..., :3] = image if image.ndim == 3 else image[..., None]
        rgba[..., 3] = 255
        return rgba
    if image.getexif().get(274, 1) != 1:
        image = ImageOps.exif_transpose(image)
    return np.asarray(image if image.mode == "RGBA" else image.convert("RGBA"))


@dataclass(frozen=True, eq=False)
class PixelGrid:
    """Sorted #RRGGBB colors and row-major indices. A value of -1 is transparent."""

    palette: tuple[str, ...]
    indices: NDArray[np.int32]

    def to_image(self, scale: int = 1) -> Image.Image:
        """Render the grid as a Pillow image using integer nearest-neighbor magnification."""
        if isinstance(scale, bool) or not isinstance(scale, Integral) or scale < 1:
            raise ValueError("scale must be a positive integer")
        scale = int(scale)
        height, width = self.indices.shape
        if width * height * scale * scale > 33_554_432:
            raise ValueError("the scaled preview would exceed 33,554,432 pixels")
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
    size: int | tuple[int, int] = 30,
    remove_background: bool = True,
) -> PixelGrid:
    """Turn an sRGB Pillow image or uint8 grayscale, RGB or RGBA array into a pixel grid.

    An integer sets both sides of the square. A (width, height) pair stretches
    the prepared square to those dimensions. Each side must be in 1..160.
    By default, remove solid backgrounds connected to the image border.
    Set remove_background=False to keep the source background.
    """
    if not isinstance(remove_background, bool):
        raise TypeError("remove_background must be a boolean")
    width, height = _dimensions(size)
    rgba = convert(_source(image), width, height, remove_background)
    visible = rgba[..., 3] != 0
    colors, labels = np.unique(rgba[visible, :3], axis=0, return_inverse=True)
    indices = np.full((height, width), -1, dtype=np.int32)
    indices[visible] = labels.ravel()
    palette = tuple("#" + color.tobytes().hex().upper() for color in colors)
    return PixelGrid(palette, indices)
