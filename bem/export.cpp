#include "bem/export.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/geometry/geometry.hpp"
#include "core/settings.hpp"

namespace thbem {
namespace {

constexpr int corners_per_circle = 96;
/// How far the strip that stands for a measuring electrode on the wall extends into the water.
constexpr double strip_thickness = 1.0 / 100;

/// Edges one after the other with the same condition become one segment.
struct Piece {
  int material = 0;
  std::vector<Complex> points;
};

class Exporter {
 public:
  Exporter(const Model& model, const std::string& name, const std::string& created) : geometry_(make_geometry(model)) {
    document_.name = name;
    document_.created = created;
    int count = 0;
    for (const Electrode& electrode : model.electrodes) electrode_material_.push_back(electrode.is_supply() ? ++count : 0);
    insulated_ = ++count;
    interface_ = ++count;
    document_.domains.push_back({1, geometry_.conductivity[0], {}, 0});
  }

  BemDocument run() {
    add_trough();
    for (std::size_t i = 1; i < geometry_.loops.size(); ++i) add_body(geometry_.loops[i]);
    for (const CircleEdge& circle : geometry_.circles) add_circle(circle);
    return std::move(document_);
  }

 private:
  // --- Points and segments ---

  int add_point(Complex P) {
    P = geometry_.to_model(P);
    const double same_point = settings::same_point / geometry_.scale;
    for (const auto& [id, other] : document_.points)
      if (std::abs(other - P) < same_point) return id;
    const int id = static_cast<int>(document_.points.size()) + 1;
    document_.points[id] = P;
    return id;
  }

  int add_segment(const Piece& piece) {
    BemDocument::Segment segment;
    segment.material = piece.material;
    for (Complex P : piece.points) segment.vertices.push_back(add_point(P));
    const int id = static_cast<int>(document_.segments.size()) + 1;
    document_.segments[id] = segment;
    return id;
  }

  /// Points along a curve without the first one. Arcs become polygons.
  static void append(std::vector<Complex>& points, const Curve& curve) {
    const int count = curve.is_arc() ? static_cast<int>(std::ceil(std::abs(curve.sweep) / (2 * pi) * corners_per_circle - 1e-9)) : 1;
    for (int i = 1; i <= count; ++i) points.push_back(point_at(curve, static_cast<double>(i) / count));
  }

  void append(std::vector<Piece>& pieces, int material, const Curve& curve) const {
    if (pieces.empty() || pieces.back().material != material) pieces.push_back({material, {curve.a}});
    append(pieces.back().points, curve);
  }

  void set_material(BemDocument::Boundary& boundary, const Edge& edge) const { set_material(boundary, edge.condition, edge.electrode, edge.voltage); }
  void set_material(BemDocument::Boundary& boundary, Condition condition, int electrode, double voltage) const {
    if (condition == Condition::Supply) boundary.materials[electrode_material_[electrode]] = {1, 0, voltage};
    if (condition == Condition::Insulated) boundary.materials[insulated_] = {0, 1, 0};
  }

  int material_of(const Edge& edge) const {
    if (edge.condition == Condition::Supply) return electrode_material_[edge.electrode];
    return edge.condition == Condition::Insulated ? insulated_ : interface_;
  }

  void add_domain(double conductivity, BemDocument::Boundary boundary) {
    document_.domains.push_back({static_cast<int>(document_.domains.size()) + 1, conductivity, {std::move(boundary)}, 0});
  }

  // --- Trough ---

  /// Strip of metal along the wall: `inner` is its border with the water, in the running direction of the wall.
  struct Strip {
    std::vector<Complex> inner;
    std::vector<Complex> outline;  // counterclockwise: along the walls, then back along `inner`
  };

  void add_trough() {
    const Loop& trough = geometry_.loops[0];
    std::vector<Edge> edges(geometry_.edges.begin(), geometry_.edges.begin() + trough.count);
    BemDocument::Boundary water;
    std::vector<Strip> strips(edges.size());
    for (std::size_t i = 0; i < edges.size(); ++i)
      if (edges[i].condition == Condition::Floating) strips[i] = make_strip(edges, i);

    std::vector<Piece> pieces;
    for (std::size_t i = 0; i < edges.size(); ++i) {
      if (edges[i].condition == Condition::Floating) {
        pieces.push_back({interface_, strips[i].inner});
        continue;
      }
      // Where a strip covers the start or end of a wall, the wall begins later or ends earlier.
      Curve wall = edges[i].curve;
      const Strip &before = strips[(i + edges.size() - 1) % edges.size()], &after = strips[(i + 1) % edges.size()];
      if (!before.inner.empty()) wall.a = before.inner.back();
      if (!after.inner.empty()) wall.b = after.inner.front();
      append(pieces, material_of(edges[i]), wall);
      set_material(water, edges[i]);
    }

    std::vector<int> interface_segment;
    for (const Piece& piece : pieces) {
      water.segments.push_back(add_segment(piece));
      if (piece.material == interface_) interface_segment.push_back(water.segments.back());
    }
    document_.domains[0].boundaries.push_back(water);

    std::size_t strip_index = 0;
    for (const Strip& strip : strips) {
      if (strip.inner.empty()) continue;
      BemDocument::Boundary boundary;
      boundary.segments = {add_segment({insulated_, strip.outline}), -interface_segment[strip_index++]};
      boundary.materials[insulated_] = {0, 1, 0};
      add_domain(metal_conductivity, boundary);
    }
  }

  /// One end of a strip. In a corner of up to 135 degrees it lies on the other wall, otherwise at right angles
  /// above the end of the electrode.
  struct StripEnd {
    Complex corner, other_wall;  // direction of the other wall, away from the corner
    double omega;                // angle of the water between both walls

    bool on_wall() const { return omega < 0.76 * pi; }
    Complex at(double thickness, Complex inwards) const { return corner + thickness * (on_wall() ? other_wall / std::sin(omega) : inwards); }
    /// Largest thickness for which the end stays on the other wall.
    double room(double wall_length) const { return on_wall() ? wall_length * std::sin(omega) : std::numeric_limits<double>::infinity(); }
  };

  static double positive_angle(Complex direction) { return std::arg(direction) > 0 ? std::arg(direction) : std::arg(direction) + 2 * pi; }

  Strip make_strip(const std::vector<Edge>& edges, std::size_t index) const {
    const std::size_t count = edges.size(), previous = (index + count - 1) % count, next = (index + 1) % count;
    const Curve& wall = edges[index].curve;
    const Complex along = tangent_at(wall, 0), inwards = Complex(0, 1) * along;
    const Complex back = -tangent_at(edges[previous].curve, 1), onwards = tangent_at(edges[next].curve, 0);
    const StripEnd start{wall.a, back, positive_angle(back / along)}, end{wall.b, onwards, positive_angle(-along / onwards)};

    double room = std::min(start.room(length(edges[previous].curve)), end.room(length(edges[next].curve)));
    for (std::size_t i = 0; i < geometry_.edges.size(); ++i)
      if (i != previous && i != index && i != next) room = std::min(room, distance(wall, geometry_.edges[i].curve));
    for (const CircleEdge& circle : geometry_.circles) room = std::min(room, distance(wall, circle.circle));
    const double thickness = std::min(strip_thickness, room / 2);

    Strip strip;
    const Complex first = start.at(thickness, inwards), last = end.at(thickness, inwards);
    if (start.on_wall()) strip.outline.push_back(first);
    else strip.inner.push_back(wall.a);
    strip.outline.insert(strip.outline.end(), {wall.a, wall.b});
    strip.inner.insert(strip.inner.end(), {first, last});
    if (end.on_wall()) strip.outline.push_back(last);
    else strip.inner.push_back(wall.b);
    return strip;
  }

  // --- Free bodies ---

  void add_body(const Loop& loop) {
    std::vector<Piece> pieces;
    const Edge& first = geometry_.edges[loop.first];  // all edges have the same condition
    for (int i = loop.first; i < loop.first + loop.count; ++i) append(pieces, material_of(geometry_.edges[i]), geometry_.edges[i].curve);
    add_closed(pieces.front(), first.condition, first.electrode, first.voltage, first.condition == Condition::Interface ? geometry_.conductivity[first.region] : 0);
  }

  void add_circle(const CircleEdge& circle) {
    Piece piece;
    piece.material = circle.condition == Condition::Supply ? electrode_material_[circle.electrode] : circle.condition == Condition::Insulated ? insulated_ : interface_;
    piece.points = {circle.circle.center + circle.circle.radius};
    append(piece.points, make_arc(circle.circle.center, circle.circle.radius, 0, -2 * pi));  // the water is on the left
    add_closed(piece, circle.condition, circle.electrode, circle.voltage, circle.conductivity);
  }

  void add_closed(const Piece& piece, Condition condition, int electrode, double voltage, double conductivity) {
    const int segment = add_segment(piece);
    BemDocument::Boundary water;
    water.segments = {segment};
    set_material(water, condition, electrode, voltage);
    document_.domains[0].boundaries.push_back(water);
    if (condition != Condition::Interface && condition != Condition::Floating) return;
    BemDocument::Boundary inside;
    inside.segments = {-segment};
    add_domain(condition == Condition::Floating ? metal_conductivity : conductivity, inside);
  }

  Geometry geometry_;
  BemDocument document_;
  std::vector<int> electrode_material_;  // per electrode of the model
  int insulated_ = 0, interface_ = 0;
};

}  // namespace

BemDocument export_document(const Model& model, const std::string& name, const std::string& created) { return Exporter(model, name, created).run(); }

}  // namespace thbem
