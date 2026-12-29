#include "core/model/validation.hpp"

#include <algorithm>
#include <cmath>

#include "core/error.hpp"
#include "core/model/body_checks.hpp"
#include "core/settings.hpp"

namespace thbem {
namespace {

/// A piece of the trough wall that belongs to an electrode.
struct EdgePiece {
  const Electrode* electrode;
  int side;
  Interval interval;
  Curve curve;
};

class Validator : BodyChecks {
 public:
  explicit Validator(const Model& model) : BodyChecks("trough"), model_(model) {}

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
    set_area(corners(model_.trough));
  }

  // --- Single objects ---

  void check_ids() {
    for (const Electrode& electrode : model_.electrodes) check_new_id(electrode.id);
    if (model_.reference && !ids_.contains(*model_.reference))
      throw Error("unknown_reference", "The reference " + quoted(*model_.reference) + " is not an electrode.", {*model_.reference});
    for (const Obstacle& obstacle : model_.obstacles) check_new_id(obstacle.id);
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

  void check_bodies() {
    for (const Body& body : bodies_) check_gap(check_inside(body), {body.id});
    for (std::size_t i = 0; i < bodies_.size(); ++i)
      for (std::size_t j = i + 1; j < bodies_.size(); ++j) check_apart(bodies_[i], bodies_[j]);
  }

  void check_probes() {
    for (const Electrode& electrode : model_.electrodes)
      if (const PointShape* probe = electrode.probe()) check_point_inside(electrode.id, probe->position);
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
  std::vector<EdgePiece> pieces_;
  std::vector<Body> bodies_;
};

}  // namespace

void validate(const Model& model) { Validator(model).run(); }

}  // namespace thbem
