#include "core/model/magnet_model.hpp"

namespace thbem {

double angle_of(const Shape& shape) {
  if (const auto* rod = std::get_if<RodShape>(&shape)) return rod->angle;
  if (const auto* rectangle = std::get_if<RectangleShape>(&shape)) return rectangle->angle;
  return 0;
}

MagnetModel start_magnets() {
  MagnetModel model;
  model.window = {20, 12};
  model.magnets = {{"magnet1", RectangleShape{{-4, 0}, 6, 2, 0}, 1.2, 0}};
  model.obstacles = {{"iron1", RectangleShape{{3, 0}, 1.5, 7, 0}, 1000}};
  model.probes = {{"probe1", 0}};
  return model;
}

}  // namespace thbem
