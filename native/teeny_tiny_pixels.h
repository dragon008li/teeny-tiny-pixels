#pragma once

#include <stdint.h>

#if defined(_WIN32) && defined(TTP_SHARED)
#define TTP_API __declspec(dllexport)
#elif defined(TTP_SHARED)
#define TTP_API __attribute__((visibility("default")))
#else
#define TTP_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float l, a, b;
} TtpLab;

typedef struct TtpDrawing TtpDrawing;

#define TTP_MAX_EDGE 160

TTP_API int ttp_abi_version(void);

/* Input is tightly packed straight-alpha sRGB RGBA8. A drawing owns its data.
   Set remove_background to 1 to remove a border-connected plain background,
   or 0 to retain the background. Both trim transparent margins and center the
   image. Use prepare_frame to select an exact rectangle without extra padding. */
TTP_API TtpDrawing *ttp_prepare_rgba(const uint8_t *rgba, int width, int height, int remove_background);
TTP_API TtpDrawing *ttp_prepare_frame(const uint8_t *rgba, int width, int height, double x, double y,
                                      double frame_width, double frame_height);
TTP_API int ttp_source_rect(const TtpDrawing *drawing, double *xywh);

/* Rendering writes exactly columns * rows * 4 bytes. Each edge is 1..160.
   Each empty cell is transparent black. All other cells are opaque.
   Preparation returns NULL on error. Other operations return 1 on success, 0 on error. */
TTP_API int ttp_render_rgba(const TtpDrawing *drawing, int columns, int rows, uint8_t *output);
TTP_API void ttp_destroy(TtpDrawing *drawing);
TTP_API int ttp_pixelate_rgba(const uint8_t *rgba, int width, int height, int columns, int rows,
                              int remove_background, uint8_t *output);

#ifdef __cplusplus
}
#endif
