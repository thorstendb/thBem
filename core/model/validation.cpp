#include "core/model/validation.hpp"

#include <algorithm>
#include <cmath>
#include <set>

#include "core/model/outline.hpp"
#include "core/settings.hpp"

namespace thbem {
namespace {

std::string quoted(const std::string& id) { return "\"" + id + "\""; }

/// An object with a size: free electrode or obstacle.
struct Body {
  std::string id;
  Outline outline;
};

/// A piece of the trough wall that belongs to an electrode.
struct EdgePiece {
  const Electrode* electrode;
  int side;
  Interval interval;
  Curve curve;
};

class Validator {
 public:
  explicit Validator(const Model& model) : model_(model) {}

  void run() {
    check_trough();
    check_ids();
    for (const Electrode& electrode : model_.electrodes) check_electrode(electrode);
    for (const Obstacle& obstacle : model_.obstacles) check_obstacle(obstacle);
    check_supply();
    check_edge_pieces();
    check_bodies();
    check_probes();
    check_display();
  }

 private:
  // --- Trough ---

  void check_trough() {
    if (const auto* rectangle = std::get_if<RectangleTrough>(&model_.trough)) {
      check_numbers("trough", {rectangle->width, rectangle->height, rectangle->center.real(), rectangle->center.imag()});
      if (rectangle->width <= 0 || rectangle->height <= 0) throw Error("too_small", "The trough needs a positive width and height.", {"trough"});
    }
    const std::vector<Complex> points = corners(model_.trough);
    check_polygon("trough", points);
    walls_ = closed_polygon(points);
    if (signed_area(walls_) <= 0) throw Error("clockwise", "The corners of the trough must be listed counterclockwise.", {"trough"});
    size_ = bounds(model_.trough).longer_side();
  }

  void check_polygon(const std::string& id, const std::vector<Complex>& points) {
    if (points.size() < 3) throw Error("invalid_value", quoted(id) + " needs at least three corners.", {id});
    for (Complex P : points) check_numbers(id, {P.real(), P.imag()});
    const std::vector<Curve> curves = closed_polygon(points);
    double largest = 0;
    for (const Curve& curve : curves) largest = std::max(largest, length(curve));
    for (const Curve& curve : curves)
      if (length(curve) <= settings::same_point * largest) throw Error("invalid_value", quoted(id) + " has two corners in the same place.", {id});
    for (std::size_t i = 0; i < curves.size(); ++i) {
      const Curve& next = curves[(i + 1) % curves.size()];
      const Complex bend = tangent_at(next, 0) / tangent_at(curves[i], 1);
      if (std::abs(std::abs(std::arg(bend)) - pi) < 1e-6) throw Error("self_intersection", "The outline of " + quoted(id) + " runs back on itself.", {id});
      for (std::size_t j = i + 1; j < curves.size(); ++j) {
        const bool neighbours = j == i + 1 || (i == 0 && j + 1 == curves.size());
        if (!neighbours && distance(curves[i], curves[j]) <= settings::same_point * largest)
          throw Error("self_intersection", "The outline of " + quoted(id) + " crosses or touches itself.", {id});
      }
    }
  }

  // --- Single objects ---

  void check_numbers(const std::string& id, std::initializer_list<double> numbers) {
    for (double number : numbers)
      if (!std::isfinite(number)) throw Error("invalid_value", quoted(id) + " contains an invalid number.", {id});
  }

  void check_ids() {
    std::set<std::string> ids;
    const auto add = [&](const std::string& id) {
      if (id.empty()) throw Error("invalid_value", "Every electrode and obstacle needs an id.");
      if (!ids.insert(id).second) throw Error("duplicate_id", "The id " + quoted(id) + " is used twice.", {id});
    };
    for (const Electrode& electrode : model_.electrodes) add(electrode.id);
    if (model_.reference && !ids.contains(*model_.reference))
      throw Error("unknown_reference", "The reference " + quoted(*model_.reference) + " is not an electrode.", {*model_.reference});
    for (const Obstacle& obstacle : model_.obstacles) add(obstacle.id);
  }

  void at_least(const std::string& id, const char* what, double value, double part_of_size) {
    if (value >= part_of_size * size_ * (1 - 1e-9)) return;
    throw Error("too_small", "The " + std::string(what) + " of " + quoted(id) + " must be at least 1/" +
                std::to_string(std::lround(1 / part_of_size)) + " of the longer side of the trough.", {id});
  }

  void check_shape(const std::string& id, const Shape& shape) {
    if (const auto* point = std::get_if<PointShape>(&shape)) {
      check_numbers(id, {point->position.real(), point->position.imag()});
    } else if (const auto* circle = std::get_if<CircleShape>(&shape)) {
      check_numbers(id, {circle->center.real(), circle->center.imag(), circle->radius});
      at_least(id, "radius", circle->radius, settings::minimum_radius);
    } else if (const auto* rod = std::get_if<RodShape>(&shape)) {
      check_numbers(id, {rod->center.real(), rod->center.imag(), rod->length, rod->thickness, rod->angle});
      at_least(id, "length", rod->length, settings::minimum_thickness);
      at_least(id, "thickness", rod->thickness, settings::minimum_thickness);
    } else if (const auto* rectangle = std::get_if<RectangleShape>(&shape)) {
      check_numbers(id, {rectangle->center.real(), rectangle->center.imag(), rectangle->width, rectangle->height, rectangle->angle});
      at_least(id, "width", rectangle->width, settings::minimum_thickness);
      at_least(id, "height", rectangle->height, settings::minimum_thickness);
    } else if (const auto* arc = std::get_if<ArcShape>(&shape)) {
      check_arc(id, *arc);
    } else if (const auto* polygon = std::get_if<PolygonShape>(&shape)) {
      check_polygon(id, polygon->points);
    }
  }

  void check_arc(const std::string& id, const ArcShape& arc) {
    check_numbers(id, {arc.center.real(), arc.center.imag(), arc.radius, arc.thickness, arc.start, arc.end});
    at_least(id, "thickness", arc.thickness, settings::minimum_thickness);
    at_least(id, "inner radius", arc.radius - arc.thickness / 2, settings::minimum_radius);
    const std::vector<Curve> curves = outline(arc, 0).curves;
    at_least(id, "length", length(curves[2]), settings::minimum_radius);
    if (std::abs(curves[0].sweep) > 1.5 * pi && distance(curves[1], curves[3]) < settings::minimum_gap * size_)
      throw Error("too_close", "The ends of " + quoted(id) + " are too close to each other.", {id});
  }

  void check_electrode(const Electrode& electrode) {
    if (electrode.is_supply()) {
      if (!electrode.voltage) throw Error("no_voltage", "The supply electrode " + quoted(electrode.id) + " has no voltage.", {electrode.id});
      check_numbers(electrode.id, {*electrode.voltage});
    }
    if (const Shape* shape = electrode.free_shape()) {
      check_shape(electrode.id, *shape);
      if (!electrode.probe()) bodies_.push_back({electrode.id, outline(*shape, settings::minimum_radius * size_)});
    } else {
      check_edge_placement(electrode, *electrode.edge());
    }
  }

  void check_obstacle(const Obstacle& obstacle) {
    if (std::holds_alternative<PointShape>(obstacle.shape)) throw Error("invalid_value", "The obstacle " + quoted(obstacle.id) + " cannot be a point.", {obstacle.id});
    check_numbers(obstacle.id, {obstacle.conductivity});
    if (obstacle.conductivity < 0) throw Error("invalid_value", "The conductivity of " + quoted(obstacle.id) + " must not be negative.", {obstacle.id});
    check_shape(obstacle.id, obstacle.shape);
    bodies_.push_back({obstacle.id, outline(obstacle.shape, 0)});
  }

  void check_supply() {
    if (std::none_of(model_.electrodes.begin(), model_.electrodes.end(), [](const Electrode& e) { return e.is_supply(); }))
      throw Error("no_supply", "At least one supply electrode is needed.");
  }

  // --- Electrodes on the wall ---

  void check_edge_placement(const Electrode& electrode, const EdgePlacement& placement) {
    const std::string& id = electrode.id;
    if (placement.side < 1 || placement.side > static_cast<int>(walls_.size())) throw Error("unknown_side", quoted(id) + " is on a side that the trough does not have.", {id});
    check_numbers(id, {placement.center, placement.length.value_or(1)});
    const Curve& wall = walls_[placement.side - 1];
    if (placement.length) at_least(id, "length", *placement.length, settings::minimum_radius);
    Interval interval = edge_interval(model_.trough, placement);
    const double tolerance = settings::same_point * size_;
    if (interval.to - interval.from > length(wall) + tolerance) throw Error("too_long", quoted(id) + " is longer than its side of the trough.", {id});
    if (interval.from < -tolerance || interval.to > length(wall) + tolerance) throw Error("outside", quoted(id) + " extends beyond its side of the trough.", {id});
    const Curve curve = part(wall, std::max(0.0, interval.from / length(wall)), std::min(1.0, interval.to / length(wall)));
    pieces_.push_back({&electrode, placement.side, interval, curve});
  }

  void check_edge_pieces() {
    for (std::size_t i = 0; i < pieces_.size(); ++i) {
      for (std::size_t j = i + 1; j < pieces_.size(); ++j) {
        const EdgePiece &first = pieces_[i], &second = pieces_[j];
        const std::vector<std::string> ids{first.electrode->id, second.electrode->id};
        const double gap = distance(first.curve, second.curve);
        if (first.side == second.side) {
          if (std::min(first.interval.to, second.interval.to) - std::max(first.interval.from, second.interval.from) > -settings::same_point * size_)
            throw Error("overlap", quoted(ids[0]) + " and " + quoted(ids[1]) + " overlap or touch.", ids);
        } else if (gap <= settings::same_point * size_) {
          const bool same_voltage = first.electrode->is_supply() && second.electrode->is_supply() && *first.electrode->voltage == *second.electrode->voltage;
          if (!same_voltage) throw Error("corner", quoted(ids[0]) + " and " + quoted(ids[1]) + " touch in a corner of the trough.", ids);
          continue;
        }
        check_gap(gap, ids);
      }
    }
  }

  // --- Free objects ---

  void check_gap(double gap, const std::vector<std::string>& ids) {
    if (gap >= settings::minimum_gap * size_ * (1 - 1e-9)) return;
    const std::string other = ids.size() > 1 ? quoted(ids[1]) : "the wall of the trough";
    throw Error("too_close", quoted(ids[0]) + " and " + other + " must be at least 1/500 of the longer side of the trough apart.", ids);
  }

  void check_bodies() {
    for (const Body& body : bodies_) {
      double gap = size_;
      for (const Curve& wall : walls_) gap = std::min(gap, distance(wall, body.outline));
      if (gap == 0 || !is_inside(walls_, any_point(body.outline))) throw Error("outside", quoted(body.id) + " extends beyond the trough.", {body.id});
      check_gap(gap, {body.id});
    }
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
      for (std::size_t j = i + 1; j < bodies_.size(); ++j) {
        const Body &first = bodies_[i], &second = bodies_[j];
        const double gap = distance(first.outline, second.outline);
        if (gap == 0 || is_inside(first.outline, any_point(second.outline)) || is_inside(second.outline, any_point(first.outline)))
          throw Error("overlap", quoted(first.id) + " and " + quoted(second.id) + " overlap or touch.", {first.id, second.id});
        check_gap(gap, {first.id, second.id});
      }
    }
  }

  void check_probes() {
    for (const Electrode& electrode : model_.electrodes) {
      const PointShape* probe = electrode.probe();
      if (!probe || is_inside(walls_, probe->position)) continue;
      double gap = size_;
      for (const Curve& wall : walls_) gap = std::min(gap, distance(probe->position, wall));
      if (gap > settings::probe_tolerance * size_) throw Error("outside", quoted(electrode.id) + " is outside the trough.", {electrode.id});
    }
  }

  // --- Display ---

  void check_display() {
    const Display& display = model_.display;
    if (display.spacing && !(*display.spacing > 0 && std::isfinite(*display.spacing))) throw Error("invalid_value", "The spacing of the equipotential lines must be positive.");
    if (display.field_lines && *display.field_lines < 0) throw Error("invalid_value", "The number of field lines must not be negative.");
    if (display.field_lines && *display.field_lines > settings::maximum_lines) throw Error("too_many_lines", "At most 200 field lines are possible.");
    if (!display.spacing) return;
    double lowest = INFINITY, highest = -INFINITY;
    for (const Electrode& electrode : model_.electrodes)
      if (electrode.is_supply()) lowest = std::min(lowest, *electrode.voltage), highest = std::max(highest, *electrode.voltage);
    if ((highest - lowest) / *display.spacing > settings::maximum_lines) throw Error("too_many_lines", "At most 200 equipotential lines are possible. Increase the spacing.");
  }

  const Model& model_;
  std::vector<Curve> walls_;
  double size_ = 0;  // longer side of the trough
  std::vector<EdgePiece> pieces_;
  std::vector<Body> bodies_;
};

}  // namespace

void validate(const Model& model) { Validator(model).run(); }

}  // namespace thbem
