#pragma once

#include "raster.hpp"

namespace ttp {
struct Glint {
    double y, x;
    Lab ink;
    double base, width, radius, opacity, strength;
};

std::vector<Glint> glints(const Source &source);
void keep_glints(Pixels &view, int cols, int rows, const std::vector<Glint> &points);
}
