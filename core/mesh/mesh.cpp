#include "core/mesh/mesh.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/error.hpp"
#include "core/mesh/corner_exponent.hpp"

namespace thbem {
namespace {

bool is_electrode(Condition condition) { return condition == Condition::Supply || condition == Condition::Floating; }

/// Whether there are unknowns on the edge. They need corner exponents and short panels, known currents do not.
bool has_unknowns(Condition condition) { return condition != Condition::Magnet && condition != Condition::Window; }

class Mesher {
 public:
  Mesher(const Geometry& geometry, int p, double length_per_distance)
      : geometry_(geometry), length_per_distance_(length_per_distance), mesh_{p, gauss_rule(p), {}, {}} {}

  Mesh run() {
    find_corners();
    for (std::size_t edge = 0; edge < geometry_.edges.size(); ++edge)
      if (geometry_.edges[edge].condition != Condition::Window) divide(static_cast<int>(edge), 0, 1, beta_start_[edge], beta_end_[edge]);
    for (std::size_t circle = 0; circle < geometry_.circles.size(); ++circle) add_waves(circle);
    return std::move(mesh_);
  }

 private:
  // --- Step 1: corner exponents ---

  void find_corners() {
    beta_start_.assign(geometry_.edges.size(), 1);
    beta_end_.assign(geometry_.edges.size(), 1);
    for (const Loop& loop : geometry_.loops) {
      if (!has_unknowns(geometry_.edges[loop.first].condition)) continue;
      for (int i = 0; i < loop.count; ++i) {
        const int before = loop.first + i, after = loop.first + (i + 1) % loop.count;
        const int beta = beta_between(geometry_.edges[before], geometry_.edges[after]);
        beta_end_[before] = beta_start_[after] = beta;
        if (beta > 1) corners_.push_back(geometry_.edges[after].curve.a);
      }
    }
  }

  static int beta_between(const Edge& before, const Edge& after) {
    const double omega = pi - std::arg(tangent_at(after.curve, 0) / tangent_at(before.curve, 1));
    if (before.condition == Condition::Interface) return std::abs(omega - pi) < settings::almost_straight_degrees * pi / 180 ? 1 : 3;
    return corner_exponent(omega, is_electrode(before.condition) != is_electrode(after.condition));
  }

  // --- Step 2: panels ---

  /// Adds panels for a part of an edge, given as fractions of its length.
  void divide(int edge, double from, double to, int beta_from, int beta_to) {
    const Curve piece = part(geometry_.edges[edge].curve, from, to);
    if (must_be_divided(edge, piece, beta_from, beta_to)) {
      const double middle = (from + to) / 2;
      divide(edge, from, middle, beta_from, 1);
      divide(edge, middle, to, 1, beta_to);
      return;
    }
    if (static_cast<int>(mesh_.panels.size() + 1) * mesh_.p > settings::maximum_unknowns)
      throw Error("too_fine", "The arrangement needs too many unknowns. Increase narrow gaps or remove objects.");
    const Complex middle = point_at(piece, 0.5);
    if (beta_to > 1) add_panel(edge, piece.b, piece.a, middle, beta_to, -1);  // the corner is always at a
    else add_panel(edge, piece.a, piece.b, middle, beta_from, 1);
  }

  void add_panel(int edge, Complex a, Complex b, Complex middle, int beta, double s) {
    mesh_.panels.push_back({make_panel_shape(a, b, middle, beta, s, mesh_.p), edge});
  }

  bool must_be_divided(int edge, const Curve& piece, int beta_from, int beta_to) const {
    if (beta_from > 1 && beta_to > 1) return true;
    const bool unknowns = has_unknowns(geometry_.edges[edge].condition);
    const double longest_arc = unknowns ? settings::maximum_panel_arc_degrees : settings::maximum_magnet_arc_degrees;
    if (std::abs(piece.sweep) > (longest_arc + 0.01) * pi / 180) return true;
    if (!unknowns) return false;
    for (int i = 0; i < settings::distance_samples; ++i) {
      const Complex P = point_at(piece, i / (settings::distance_samples - 1.0));
      // The tolerance keeps rounding errors from deciding when both are equal, which is common.
      if (length(piece) > length_per_distance_ * distance_to_others(P, edge, piece) * (1 + 1e-9)) return true;
    }
    return false;
  }

  /// Distance from P to the nearest edge the piece does not touch, circle or corner with beta > 1.
  double distance_to_others(Complex P, int edge, const Curve& piece) const {
    const auto touches = [&](Complex Q) { return std::abs(Q - piece.a) < settings::same_point || std::abs(Q - piece.b) < settings::same_point; };
    double nearest = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < geometry_.edges.size(); ++i) {
      if (geometry_.edges[i].condition == Condition::Window) continue;
      const Curve& other = geometry_.edges[i].curve;
      if (static_cast<int>(i) != edge && !touches(other.a) && !touches(other.b)) nearest = std::min(nearest, distance(P, other));
    }
    for (const CircleEdge& other : geometry_.circles) nearest = std::min(nearest, std::abs(P - other.circle.center) - other.circle.radius);
    for (Complex corner : corners_)
      if (!touches(corner)) nearest = std::min(nearest, std::abs(P - corner));
    return nearest;
  }

  // --- Step 3: waves ---

  void add_waves(std::size_t index) {
    if (geometry_.circles[index].condition == Condition::Wire) return mesh_.waves.push_back(0);
    const Circle& circle = geometry_.circles[index].circle;
    const double R = circle.radius;
    double d = std::numeric_limits<double>::infinity();
    for (const Edge& edge : geometry_.edges)
      if (edge.condition != Condition::Window) d = std::min(d, distance(circle.center, edge.curve));
    for (std::size_t i = 0; i < geometry_.circles.size(); ++i)
      if (i != index) d = std::min(d, R + distance(circle, geometry_.circles[i].circle) / 2);
    const double decay = std::log((d + std::sqrt(d * d - R * R)) / R);  // a wave loses exp(-k decay) on its way
    const double M = std::ceil(settings::wave_digits_per_polynomial * mesh_.p * std::log(10.0) / decay);
    mesh_.waves.push_back(static_cast<int>(std::clamp(M, 2.0, static_cast<double>(settings::maximum_waves))));
  }

  const Geometry& geometry_;
  double length_per_distance_;
  Mesh mesh_;
  std::vector<int> beta_start_, beta_end_;  // per edge
  std::vector<Complex> corners_;            // with beta > 1
};

}  // namespace

Mesh make_mesh(const Geometry& geometry, int p, double length_per_distance) { return Mesher(geometry, p, length_per_distance).run(); }

}  // namespace thbem
