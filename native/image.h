#pragma once

#include "teeny_tiny_pixels.h"

#define TTP_AUTO_COLORS (-1)

#ifdef __cplusplus
extern "C" {
#endif

/* Convert tightly packed, straight-alpha sRGB RGBA8 to a compact RGB8 palette
   and row-major int32 labels. Reserve 3 * columns * rows bytes for out_rgb and
   columns * rows entries for out_indices. Pass NULL and 0 for no fixed palette.
   A zero limit keeps all available colors. TTP_AUTO_COLORS estimates the count
   from the visible grid and requires no fixed palette. Positive limits use the
   given budget, up to 256 without a palette. Returns the used color count, 0 for
   a transparent image or -1 for invalid arguments. Empty cells have label -1. */
TTP_API int ttp_pixelate_rgba(const uint8_t *rgba, int width, int height, int columns, int rows,
                              const uint8_t *palette_rgb, int palette_size, int limit, float detail,
                              int lines, uint8_t *out_rgb, int32_t *out_indices);

#ifdef __cplusplus
}
#endif
