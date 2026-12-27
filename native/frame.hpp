#pragma once

#include "raster.hpp"

namespace ttp {
Pixels frame_image(const uint8_t *rgba, int width, int height, bool remove_background,
                   double *rect = nullptr);
Pixels sample_frame(const uint8_t *rgba, int width, int height, double x, double y, double w, double h);
}
