#include "core/geometry/builder.hpp"

#include <algorithm>

namespace thbem {

GeometryBuilder::GeometryBuilder(const Bounds& area) {
  geometry_.origin = area.center;
  geometry_.scale = 1 / area.longer_side();
  geometry_.width = area.width * geometry_.scale;
  geometry_.height = area.height * geometry_.scale;
  geometry_.conductivity = {1};
}

void GeometryBuilder::add_edge(Edge kind, const Curve& curve) {
  kind.curve = transformed(curve, geometry_.origin, geometry_.scale);
  geometry_.edges.push_back(kind);
}

void GeometryBuilder::close_loop(int first, Loop::Inside inside, int index) {
  Loop loop{first, static_cast<int>(geometry_.edges.size()) - first, inside, index, geometry_.edges[first].curve.a, geometry_.edges[first].curve.a};
  const auto include = [&](Complex low, Complex high) {
    loop.low = {std::min(loop.low.real(), low.real()), std::min(loop.low.imag(), low.imag())};
    loop.high = {std::max(loop.high.real(), high.real()), std::max(loop.high.imag(), high.imag())};
  };
  for (int i = first; i < first + loop.count; ++i) {
    const Curve& curve = geometry_.edges[i].curve;
    include(curve.a, curve.a);
    if (!curve.is_arc()) continue;
    const double radius = std::abs(curve.a - curve.center);  // simply the whole circle
    include(curve.center - Complex(radius, radius), curve.center + Complex(radius, radius));
  }
  geometry_.loops.push_back(loop);
}

void GeometryBuilder::add_body(const std::vector<Curve>& outline, const Edge& kind, Loop::Inside inside, int index) {
  const int first = static_cast<int>(geometry_.edges.size());
  for (auto curve = outline.rbegin(); curve != outline.rend(); ++curve) add_edge(kind, reversed(*curve));
  close_loop(first, inside, index);
}

void GeometryBuilder::add_circle(const Circle& circle, const Edge& kind, double conductivity) {
  geometry_.circles.push_back({{geometry_.to_scaled(circle.center), circle.radius * geometry_.scale}, kind.condition, kind.electrode, kind.voltage, conductivity});
}

}  // namespace thbem
