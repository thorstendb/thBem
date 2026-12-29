// Example models of the magnetic field used by several tests.
#pragma once

#include <string>
#include <vector>

#include "core/magnet_simulation.hpp"
#include "core/model/magnet_model.hpp"

namespace thbem::test {

struct MagnetExample {
  std::string name;
  MagnetModel model;
};

/// Different arrangements that together use every kind of object and shape.
inline std::vector<MagnetExample> magnet_examples() {
  MagnetModel wires;
  wires.window = {20, 12, {1, -0.5}};
  wires.wires = {{"in", {-3, 0.3}, 0.4, -500}, {"out", {4, 0}, 0.2, 500}};
  wires.obstacles = {{"core", RectangleShape{{0.5, 0}, 1.5, 6, 10}, 1000}, {"cold", CircleShape{{7.5, 2}, 1}, 0}};

  MagnetModel single_wire;
  single_wire.window = {10, 10};
  single_wire.wires = {{"wire", {0.1, 0.2}, 0.3, 100}};

  MagnetModel horseshoe;
  horseshoe.window = {20, 14};
  horseshoe.magnets = {{"horseshoe", ArcShape{{-1.5, 0}, 3, 1.5, 60, 300}, 0.4, 0}};
  horseshoe.obstacles = {{"keeper", RodShape{{3, 0}, 7, 1, 90}, 1000}};
  horseshoe.lines = 40;

  MagnetModel shapes;
  shapes.window = {24, 16};
  shapes.magnets = {{"round", CircleShape{{-7, 3}, 1.5}, 0.8, 50}, {"free", PolygonShape{{{-9, -5}, {-5, -4.5}, {-6.5, -2}}}, -1, 200}, {"rod", RodShape{{1, -5}, 5, 0.8, -20}, 1.2, 90}};
  shapes.obstacles = {{"bow", ArcShape{{2, 3}, 2.5, 0.7, 200, 40}, 200}, {"glass", CircleShape{{8, -2}, 1.2}, 1}, {"wedge", PolygonShape{{{-2, -1}, {1, -1.5}, {-1, 1}}}, 5}, {"shield", RodShape{{8, 4}, 4, 0.5, 60}, 0}};
  shapes.wires = {{"wire", {-2.5, 5}, 0.3, 900}};

  return {{"start", start_magnets()}, {"wires", wires}, {"single wire", single_wire}, {"horseshoe", horseshoe}, {"shapes", shapes}};
}

/// Points spread over the window, in cm.
inline std::vector<Complex> points_in(const MagnetModel& model, int across = 41) {
  std::vector<Complex> points;
  for (int i = 0; i < across; ++i)
    for (int j = 0; j < across; ++j)
      points.push_back(model.window.center + Complex(((i + 0.5) / across - 0.5) * model.window.width, ((j + 0.5) / across - 0.5) * model.window.height));
  return points;
}

}  // namespace thbem::test
