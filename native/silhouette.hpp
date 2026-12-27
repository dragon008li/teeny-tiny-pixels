#pragma once

#include "raster.hpp"

namespace ttp {
class Silhouette {
  public:
    explicit Silhouette(const Source &source);
    std::vector<uint8_t> render(const Plane &coverage, int cols, int rows) const;

  private:
    struct Stroke {
        std::vector<int> pixels;
        int span;
    };

    Plane spine;
    Plane common;
    double overlap;
    std::vector<Stroke> strokes;

    void connect_strokes(std::vector<uint8_t> &active, int cols, int rows, float edge) const;
};
}
