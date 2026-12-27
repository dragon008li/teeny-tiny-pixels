#include "sampling.hpp"

namespace ttp {
Drawing::Drawing(const Source &source)
    : alpha(source.alpha), silhouette(source), pigment(source), features(source), points(glints(source)) {}

Pixels Drawing::render(int columns, int rows) const {
    const auto coverage = reduce(alpha, side, side, columns, rows);
    const auto visible = silhouette.render(coverage, columns, rows);
    auto result = pigment.paint(coverage, visible, columns, rows);
    pigment.retain(result, columns, rows);
    features.apply(result, columns, rows);
    keep_glints(result, columns, rows, points);
    return result;
}
}
