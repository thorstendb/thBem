#include "core/evaluation/accuracy.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/parallel.hpp"
#include "core/settings.hpp"

namespace thbem {

Accuracy compare(const Potential& fine, const Potential& coarse) {
  const Geometry& geometry = fine.geometry();
  const int columns = std::max(1, static_cast<int>(std::lround(settings::grid_cells * geometry.width)));
  const int rows = std::max(1, static_cast<int>(std::lround(settings::grid_cells * geometry.height)));

  std::vector<double> difference(static_cast<std::size_t>(columns) * rows, -1);  // -1: no voltage here
  parallel_for(static_cast<int>(difference.size()), 16, [&](int i) {
    const Complex P(((i % columns + 0.5) / columns - 0.5) * geometry.width, ((i / columns + 0.5) / rows - 0.5) * geometry.height);
    const FieldPoint point = fine.at(P);
    if (point.place.has_voltage()) difference[i] = std::abs(point.voltage - coarse.at(P).voltage);
  });

  Accuracy result;
  int count = 0;
  for (double d : difference) {
    if (d < 0) continue;
    result.mean += d;
    result.max = std::max(result.max, d);
    ++count;
  }
  if (count > 0) result.mean /= count;
  return result;
}

}  // namespace thbem
