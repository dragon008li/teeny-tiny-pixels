#pragma once

#include "math.hpp"

namespace ttp {
inline constexpr int side = 384;
using RGB = std::array<uint8_t, 3>;
using Pixel = std::array<uint8_t, 4>;
using Pixels = std::vector<Pixel>;

struct Source {
    Pixels pixels;
    Plane alpha;
    Grid values;
};

Lab from_rgb(RGB value);
RGB to_rgb(Lab value);
inline Pixel pixel(Lab value) {
    auto rgb = to_rgb(value);
    return {rgb[0], rgb[1], rgb[2], 255};
}
inline Lab color(Pixel value) { return from_rgb({value[0], value[1], value[2]}); }
Source make_source(Pixels pixels);
Plane reduce(const Plane &data, int width, int height, int cols, int rows);
int components(const std::vector<uint8_t> &mask, int width, int height, std::vector<int> &labels);
}
