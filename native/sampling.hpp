#pragma once
#include "features.hpp"
#include "glints.hpp"
#include "pigment.hpp"
#include "silhouette.hpp"

namespace ttp {
class Drawing {
  public:
    explicit Drawing(const Source &source);
    Pixels render(int columns, int rows) const;

  private:
    Plane alpha;
    Silhouette silhouette;
    Pigment pigment;
    Features features;
    std::vector<Glint> points;
};
}
