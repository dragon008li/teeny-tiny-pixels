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

typedef struct {
    double ridge, spot, sharpen, shade, peak, shadow, saturation, hue, smooth;
} TtpProfile;

TTP_API int ttp_abi_version(void);
TTP_API const TtpProfile *ttp_profile(void);

/* Return 1 on success, 0 for invalid dimensions, settings or missing buffers.
   Input: width * height row-major OKLab pixels and optional 0..255 alpha bytes.
   The source rectangle can extend beyond the input. Detail and micro_detail
   are in [0, 1]. Outputs each need columns * rows slots. Empty cells have
   visible=0, output.l=-1. Peaks hold signed local lightness adjustments. */
TTP_API int ttp_sample(const TtpLab *image, const uint8_t *alpha, int width, int height, double x, double y,
                       double frame_width, double frame_height, int columns, int rows, float detail,
                       float micro_detail, int lines, TtpLab *output, uint8_t *visible, float *peaks);

/* Return 1 on success, 0 on error. Targets, visible and labels have columns *
   rows entries. Palette and allowed have palette_size entries. Optional masks
   are 0 for excluded entries, nonzero otherwise. Limit the count of used colors,
   keeping indices into the input palette. Empty cells have label -1.
   Smoothing=1 uses the reference profile, 0 disables neighborhood refinement. */
TTP_API int ttp_map(const TtpLab *targets, const uint8_t *visible, int columns, int rows,
                    const TtpLab *palette, int palette_size, const uint8_t *allowed, int limit,
                    float smoothing, int protect_violet, int32_t *labels);

#ifdef __cplusplus
}
#endif
