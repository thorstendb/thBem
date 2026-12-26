#include "core/geometry/geometry.hpp"

#include <algorithm>
#include <cmath>

#include "core/model/outline.hpp"
#include "core/settings.hpp"

namespace thbem {
namespace {

class Builder {
 public:
  explicit Builder(const Model& model) : model_(model) {
    const Bounds size = bounds(model.trough);
    geometry_.origin = size.center;
    geometry_.scale = 1 / size.longer_side();
    geometry_.width = size.width * geometry_.scale;
    geometry_.height = size.height * geometry_.scale;
    geometry_.conductivity = {1};
  }

  Geometry run() {
    add_trough();
    for (std::size_t i = 0; i < model_.electrodes.size(); ++i) add_free_electrode(static_cast<int>(i));
    for (const Obstacle& obstacle : model_.obstacles) add_obstacle(obstacle);
    return std::move(geometry_);
  }

 private:
  Curve scaled(const Curve& curve) const { return transformed(curve, geometry_.origin, geometry_.scale); }

  Edge electrode_edge(int index) const {
    const Electrode& electrode = model_.electrodes[index];
    Edge edge;
    edge.condition = electrode.is_supply() ? Condition::Supply : Condition::Floating;
    edge.electrode = index;
    edge.voltage = electrode.voltage.value_or(0);
    return edge;
  }

  void add_edge(Edge kind, const Curve& curve) {
    kind.curve = scaled(curve);
    geometry_.edges.push_back(kind);
  }

  void close_loop(int first, Loop::Inside inside, int index) {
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

  /// Every side of the trough is divided at the ends of its electrodes.
  void add_trough() {
    const std::vector<Curve> walls = closed_polygon(corners(model_.trough));
    const double same_point = settings::same_point / geometry_.scale;
    for (std::size_t side = 0; side < walls.size(); ++side) {
      struct Piece { double from, to; int electrode; };
      std::vector<Piece> pieces;
      for (std::size_t i = 0; i < model_.electrodes.size(); ++i) {
        const EdgePlacement* placement = model_.electrodes[i].edge();
        if (!placement || placement->side != static_cast<int>(side) + 1) continue;
        const Interval interval = edge_interval(model_.trough, *placement);
        pieces.push_back({interval.from, interval.to, static_cast<int>(i)});
      }
      std::sort(pieces.begin(), pieces.end(), [](const Piece& a, const Piece& b) { return a.from < b.from; });

      const Curve& wall = walls[side];
      const double wall_length = length(wall);
      double position = 0;  // everything before is done
      for (const Piece& piece : pieces) {
        const double from = piece.from <= same_point ? 0 : piece.from;
        const double to = piece.to >= wall_length - same_point ? wall_length : piece.to;
        if (from > position) add_edge(Edge{}, part(wall, position / wall_length, from / wall_length));
        add_edge(electrode_edge(piece.electrode), part(wall, from / wall_length, to / wall_length));
        position = to;
      }
      if (position < wall_length) add_edge(Edge{}, part(wall, position / wall_length, 1));
    }
    close_loop(0, Loop::Inside::Water, 0);
  }

  /// The outline runs counterclockwise around the body, so the water is on the left of the reversed outline.
  void add_body(const Outline& body, const Edge& kind, Loop::Inside inside, int index) {
    const int first = static_cast<int>(geometry_.edges.size());
    for (auto curve = body.curves.rbegin(); curve != body.curves.rend(); ++curve) add_edge(kind, reversed(*curve));
    close_loop(first, inside, index);
  }

  void add_circle(const Outline& body, const Edge& kind, double conductivity) {
    const Circle circle{geometry_.to_scaled(body.circle.center), body.circle.radius * geometry_.scale};
    geometry_.circles.push_back({circle, kind.condition, kind.electrode, kind.voltage, conductivity});
  }

  void add_free_electrode(int index) {
    const Electrode& electrode = model_.electrodes[index];
    if (!electrode.free_shape() || electrode.probe()) return;
    const Outline body = outline(*electrode.free_shape(), settings::minimum_radius / geometry_.scale);
    const Edge kind = electrode_edge(index);
    if (body.is_circle()) add_circle(body, kind, 0);
    else add_body(body, kind, Loop::Inside::Electrode, index);
  }

  void add_obstacle(const Obstacle& obstacle) {
    const Outline body = outline(obstacle.shape, 0);
    Edge kind;
    if (obstacle.conductivity > 0) kind.condition = Condition::Interface;
    if (body.is_circle()) {
      add_circle(body, kind, obstacle.conductivity);
    } else if (obstacle.conductivity > 0) {
      kind.region = static_cast<int>(geometry_.conductivity.size());
      geometry_.conductivity.push_back(obstacle.conductivity);
      add_body(body, kind, Loop::Inside::Region, kind.region);
    } else {
      add_body(body, kind, Loop::Inside::Nothing, -1);
    }
  }

  const Model& model_;
  Geometry geometry_;
};

}  // namespace

Geometry make_geometry(const Model& model) { return Builder(model).run(); }

}  // namespace thbem
