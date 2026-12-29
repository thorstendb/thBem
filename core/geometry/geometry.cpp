#include "core/geometry/geometry.hpp"

#include <algorithm>
#include <cmath>

#include "core/geometry/builder.hpp"
#include "core/settings.hpp"

namespace thbem {
namespace {

class TroughBuilder : GeometryBuilder {
 public:
  explicit TroughBuilder(const Model& model) : GeometryBuilder(bounds(model.trough)), model_(model) {}

  Geometry run() {
    add_trough();
    for (std::size_t i = 0; i < model_.electrodes.size(); ++i) add_free_electrode(static_cast<int>(i));
    for (const Obstacle& obstacle : model_.obstacles) add_obstacle(obstacle);
    return std::move(geometry_);
  }

 private:
  Edge electrode_edge(int index) const {
    const Electrode& electrode = model_.electrodes[index];
    Edge edge;
    edge.condition = electrode.is_supply() ? Condition::Supply : Condition::Floating;
    edge.electrode = index;
    edge.voltage = electrode.voltage.value_or(0);
    return edge;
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

  void add_free_electrode(int index) {
    const Electrode& electrode = model_.electrodes[index];
    if (!electrode.free_shape() || electrode.probe()) return;
    const Outline body = outline(*electrode.free_shape(), settings::minimum_radius / geometry_.scale);
    const Edge kind = electrode_edge(index);
    if (body.is_circle()) add_circle(body.circle, kind, 0);
    else add_body(body.curves, kind, Loop::Inside::Electrode, index);
  }

  void add_obstacle(const Obstacle& obstacle) {
    const Outline body = outline(obstacle.shape, 0);
    Edge kind;
    if (obstacle.conductivity > 0) kind.condition = Condition::Interface;
    if (body.is_circle()) {
      add_circle(body.circle, kind, obstacle.conductivity);
    } else if (obstacle.conductivity > 0) {
      kind.region = static_cast<int>(geometry_.conductivity.size());
      geometry_.conductivity.push_back(obstacle.conductivity);
      add_body(body.curves, kind, Loop::Inside::Region, kind.region);
    } else {
      add_body(body.curves, kind, Loop::Inside::Nothing, -1);
    }
  }

  const Model& model_;
};

}  // namespace

Geometry make_geometry(const Model& model) { return TroughBuilder(model).run(); }

}  // namespace thbem
