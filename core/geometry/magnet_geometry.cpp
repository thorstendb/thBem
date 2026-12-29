// The geometry of the magnetic field. Section "Rechengeometrie und Netz im Magnetfeld" of the specification.
#include "core/geometry/builder.hpp"
#include "core/numbers.hpp"

namespace thbem {
namespace {

constexpr double millitesla = 1000;  // per tesla
/// mu_0 in millitesla · cm / ampere
constexpr double mu_0 = 4 * pi * 1e-2;

class MagnetBuilder : GeometryBuilder {
 public:
  explicit MagnetBuilder(const MagnetModel& model) : GeometryBuilder(bounds(model.window)), model_(model) {}

  Geometry run() {
    add_window();
    for (const Magnet& magnet : model_.magnets) add_magnet(magnet);
    for (const MagnetObstacle& obstacle : model_.obstacles) add_obstacle(obstacle);
    for (const Wire& wire : model_.wires) add_wire(wire);
    return std::move(geometry_);
  }

 private:
  void add_window() {
    Edge kind;
    kind.condition = Condition::Window;
    for (const Curve& side : closed_polygon(corners(model_.window))) add_edge(kind, side);
    close_loop(0, Loop::Inside::Water, 0);
  }

  /// A only stays the same in scaled lengths if the remanence is divided by the scale.
  Magnetization magnetization(const Magnet& magnet) const {
    const double remanence = magnet.remanence * millitesla / geometry_.scale;
    if (const auto* arc = std::get_if<ArcShape>(&magnet.shape)) return {0, geometry_.to_scaled(arc->center), remanence * arc->radius * geometry_.scale};
    return {std::polar(1.0, (angle_of(magnet.shape) + magnet.direction) * pi / 180) * remanence};
  }

  void add_magnet(const Magnet& magnet) {
    Edge kind;
    kind.condition = Condition::Magnet;
    kind.magnet = static_cast<int>(geometry_.magnets.size());
    geometry_.magnets.push_back(magnetization(magnet));
    Outline body = outline(magnet.shape, 0);
    if (body.is_circle())
      for (int quarter = 0; quarter < 4; ++quarter) body.curves.push_back(make_arc(body.circle.center, body.circle.radius, quarter * pi / 2, (quarter + 1) * pi / 2));
    add_body(body.curves, kind, Loop::Inside::Water, 0);
  }

  void add_obstacle(const MagnetObstacle& obstacle) {
    const Outline body = outline(obstacle.shape, 0);
    Edge kind;
    if (obstacle.permeability == 0) {  // a superconductor: A is the same everywhere, like the voltage in metal
      kind.condition = Condition::Floating;
      kind.electrode = superconductors_++;
      if (body.is_circle()) add_circle(body.circle, kind, 0);
      else add_body(body.curves, kind, Loop::Inside::Electrode, kind.electrode);
      return;
    }
    kind.condition = Condition::Interface;
    const double conductivity = 1 / obstacle.permeability;
    if (body.is_circle()) return add_circle(body.circle, kind, conductivity);
    kind.region = static_cast<int>(geometry_.conductivity.size());
    geometry_.conductivity.push_back(conductivity);
    add_body(body.curves, kind, Loop::Inside::Region, kind.region);
  }

  void add_wire(const Wire& wire) {
    Edge kind;
    kind.condition = Condition::Wire;
    add_circle({wire.position, wire.radius}, kind, 0);
    geometry_.circles.back().current = mu_0 * wire.current;
  }

  const MagnetModel& model_;
  int superconductors_ = 0;
};

}  // namespace

Geometry make_geometry(const MagnetModel& model) { return MagnetBuilder(model).run(); }

}  // namespace thbem
