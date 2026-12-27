#pragma once

#include "raster.hpp"

namespace ttp {
struct Guide {
    std::array<Pixel, 5> strip{};
    std::array<Pixel, 15> cells{};
};

Guide five_rows(const Source &source);
}
