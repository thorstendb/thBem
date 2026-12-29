#include <algorithm>
#include <cmath>

#include "core/model/body_checks.hpp"
#include "core/model/validation.hpp"
#include "core/settings.hpp"

namespace thbem {
namespace {

double distance_to_outline(const Outline& body, Complex P) {
  if (body.is_circle()) return std::abs(std::abs(P - body.circle.center) - body.circle.radius);
  double nearest = INFINITY;
  for (const Curve& curve : body.curves) nearest = std::min(nearest, distance(P, curve));
  return nearest;
}

class MagnetValidator : BodyChecks {
 public:
  explicit MagnetValidator(const MagnetModel& model) : BodyChecks("window"), model_(model) {}

  void run() {
    check_window();
    check_ids();
    for (const Magnet& magnet : model_.magnets) check_magnet(magnet);
    for (const Wire& wire : model_.wires) check_wire(wire);
    for (const MagnetObstacle& obstacle : model_.obstacles) check_obstacle(obstacle);
    check_bodies();
    for (const FieldProbe& probe : model_.probes) check_point_inside(probe.id, probe.position);
    if (model_.lines && *model_.lines < 0) throw Error("invalid_value", "The number of field lines must not be negative.");
    if (model_.lines && *model_.lines > settings::maximum_lines) throw Error("too_many_lines", "At most 200 field lines are possible.");
  }

 private:
  void check_window() {
    const RectangleTrough& window = model_.window;
    check_numbers(area_, {window.width, window.height, window.center.real(), window.center.imag()});
    if (window.width <= 0 || window.height <= 0) throw Error("too_small", "The window needs a positive width and height.", {area_});
    set_area(corners(window));
  }

  void check_ids() {
    for (const Magnet& magnet : model_.magnets) check_new_id(magnet.id);
    for (const MagnetObstacle& obstacle : model_.obstacles) check_new_id(obstacle.id);
    for (const Wire& wire : model_.wires) check_new_id(wire.id);
    for (const FieldProbe& probe : model_.probes) check_new_id(probe.id);
  }

  void check_body(const std::string& id, const Shape& shape) const {
    if (std::holds_alternative<PointShape>(shape)) throw Error("invalid_value", quoted(id) + " cannot be a point.", {id});
    check_shape(id, shape);
  }

  void check_magnet(const Magnet& magnet) {
    check_numbers(magnet.id, {magnet.remanence, magnet.direction});
    check_body(magnet.id, magnet.shape);
    sources_.push_back({magnet.id, outline(magnet.shape, 0)});
  }

  void check_wire(const Wire& wire) {
    check_numbers(wire.id, {wire.current});
    const Shape shape = CircleShape{wire.position, wire.radius};
    check_shape(wire.id, shape);
    sources_.push_back({wire.id, outline(shape, 0)});
  }

  void check_obstacle(const MagnetObstacle& obstacle) {
    check_numbers(obstacle.id, {obstacle.permeability});
    if (obstacle.permeability < 0) throw Error("invalid_value", "The permeability of " + quoted(obstacle.id) + " must not be negative.", {obstacle.id});
    check_body(obstacle.id, obstacle.shape);
    obstacles_.push_back({obstacle.id, outline(obstacle.shape, 0)});
  }

  void check_bodies() const {
    for (const auto* bodies : {&sources_, &obstacles_})
      for (const Body& body : *bodies) check_inside(body);
    for (std::size_t i = 0; i < obstacles_.size(); ++i) {
      for (std::size_t j = i + 1; j < obstacles_.size(); ++j) check_apart(obstacles_[i], obstacles_[j]);
      for (const Body& source : sources_) check_apart(source, obstacles_[i]);
    }
    for (std::size_t i = 0; i < sources_.size(); ++i)
      for (std::size_t j = i + 1; j < sources_.size(); ++j)
        if (enters(sources_[i], sources_[j]) || enters(sources_[j], sources_[i])) throw Error("overlap", quoted(sources_[i].id) + " and " + quoted(sources_[j].id) + " overlap.", {sources_[i].id, sources_[j].id});
  }

  /// Whether a part of `one` just inside of its outline also lies in `other`. Touching bodies have no such part.
  bool enters(const Body& one, const Body& other) const {
    const double tolerance = settings::touching_tolerance * size_, step = settings::minimum_thickness * size_ / 4;
    std::vector<Curve> curves = one.outline.curves;
    if (one.outline.is_circle()) curves = {make_arc(one.outline.circle.center, one.outline.circle.radius, 0, 2 * pi)};
    for (const Curve& curve : curves) {
      const int count = static_cast<int>(std::ceil(length(curve) / step));
      for (int i = 0; i < count; ++i) {
        const double fraction = (i + 0.5) / count;
        const Complex P = point_at(curve, fraction) + tolerance * Complex(0, 1) * tangent_at(curve, fraction);
        if (is_inside(one.outline, P) && is_inside(other.outline, P) && distance_to_outline(other.outline, P) > tolerance / 2) return true;
      }
    }
    return false;
  }

  const MagnetModel& model_;
  std::vector<Body> sources_, obstacles_;
};

}  // namespace

void validate(const MagnetModel& model) { MagnetValidator(model).run(); }

}  // namespace thbem
