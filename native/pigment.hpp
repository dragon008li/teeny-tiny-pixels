#pragma once

#include "guide.hpp"

namespace ttp {
class Pigment {
    using Sums = std::array<double, 12>;
    struct Cue {
        Pixel ink;
        Plane coverage, shifted;
        double x, y;
    };

    std::vector<Sums> integral;
    std::vector<Cue> cues;
    Plane guide_fields(const Source &source, const Guide &guide);
    template <int N> std::array<float, N> sample(double x, double y, double w, double h) const;

  public:
    explicit Pigment(const Source &source);
    Pixels paint(const Plane &coverage, const std::vector<uint8_t> &visible, int cols, int rows) const;
    void retain(Pixels &view, int cols, int rows) const;
};
}
