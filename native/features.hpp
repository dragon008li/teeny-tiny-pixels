#pragma once

#include "raster.hpp"
#include <optional>

namespace ttp {
class Features {
  public:
    explicit Features(const Source &source);
    void apply(Pixels &view, int cols, int rows) const;

  private:
    struct Mark {
        double x, y, radius, quality;
        RGB ink;
    };
    struct Sample {
        int index;
        float weight;
    };
    struct Accent {
        double x, y, priority;
        Lab ink;
        std::vector<Sample> samples;
    };
    using Pair = std::array<Mark, 2>;

    static std::optional<Pair> dark_pair(const Source &source);
    static std::vector<Accent> accents(const Source &source);
    void preserve(Pixels &view, int cols, int rows, double edge) const;
    void reinforce(Pixels &view, int cols, int rows, double edge) const;
    void keep_marks(Pixels &view, int cols, int rows, double edge) const;

    std::optional<Pair> pair;
    std::vector<Accent> points;
};
}
