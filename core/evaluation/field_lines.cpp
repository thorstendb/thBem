#include "core/evaluation/field_lines.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

#include "core/formulas/circle.hpp"
#include "core/parallel.hpp"

namespace thbem {
namespace {

/// The parts of the electrodes from which current flows into the water, one behind the other.
class CurrentSources {
 public:
  /// Adds a part of a boundary. current_until(x) is the current from its start to x, for x from -1 to 1.
  void add(const std::function<double(double)>& current_until, std::function<Complex(double)> point, int samples) {
    double before = current_until(-1);
    for (int i = 0; i < samples; ++i) {
      const double from = -1 + 2.0 * i / samples, to = -1 + 2.0 * (i + 1) / samples;
      const double after = current_until(to);
      if (after > before) {
        total_ += after - before;
        intervals_.push_back({total_, after - before, from, to, point});
      }
      before = after;
    }
  }

  double total() const { return total_; }

  /// The point up to which the given part of the total current has entered the water.
  Complex point_at_current(double current) const {
    auto interval = std::lower_bound(intervals_.begin(), intervals_.end(), current, [](const Interval& i, double value) { return i.until < value; });
    if (interval == intervals_.end()) --interval;
    const double fraction = std::clamp(1 - (interval->until - current) / interval->current, 0.0, 1.0);
    return interval->point(interval->from + fraction * (interval->to - interval->from));
  }

 private:
  struct Interval {
    double until, current;  // total current at the end, current of this interval
    double from, to;
    std::function<Complex(double)> point;
  };
  std::vector<Interval> intervals_;
  double total_ = 0;
};

/// Integral of q along a panel from x = -1: the antiderivative of P_k is (P_{k+1} - P_{k-1}) / (2k+1).
double panel_current(const RealRow& q, int p, double x) {
  RealRow P;
  legendre_P(x, p + 1, P.data());
  double sum = q[0] * (x + 1);
  for (int k = 1; k < p; ++k) sum += q[k] * (P[k + 1] - P[k - 1]) / (2 * k + 1);
  return sum / 2;
}

/// Integral of q along a circle from the angle -pi.
double circle_current(const std::vector<double>& q, double radius, double phi) {
  double sum = q[0] * phi;
  for (int k = 1; k <= static_cast<int>(q.size()) / 2; ++k) sum += (q[2 * k - 1] * std::sin(k * phi) - q[2 * k] * std::cos(k * phi)) / k;
  return sum * radius;
}

CurrentSources sources_of(const Potential& potential, const std::function<bool(Condition, int)>& chosen) {
  const Geometry& geometry = potential.geometry();
  const Mesh& mesh = potential.mesh();
  CurrentSources sources;
  for (std::size_t j = 0; j < mesh.panels.size(); ++j) {
    const Edge& edge = geometry.edges[mesh.panels[j].edge];
    if (!chosen(edge.condition, edge.electrode)) continue;
    const PanelShape& shape = mesh.panels[j].shape;
    const RealRow& q = potential.boundary().panels[j].q;
    const auto start = [&shape, &edge](double x) {  // slightly in the water
      const Complex P = point_at_x(shape, x);
      return P + settings::field_line_error * 1e-2 * Complex(0, 1) * tangent_at(edge.curve, nearest_fraction(edge.curve, P));
    };
    sources.add([&](double x) { return panel_current(q, mesh.p, x); }, start, 64);
  }
  for (std::size_t j = 0; j < geometry.circles.size(); ++j) {
    const CircleEdge& edge = geometry.circles[j];
    if (!chosen(edge.condition, edge.electrode)) continue;
    const Circle circle = edge.circle;
    const std::vector<double>& q = potential.boundary().circles[j].q;
    const auto start = [circle](double x) { return circle.center + std::polar(circle.radius + settings::field_line_error * 1e-2, pi * x); };
    sources.add([&](double x) { return circle_current(q, circle.radius, pi * x); }, start, 256);
  }
  return sources;
}

/// Follows the current from P with the method of Bogacki and Shampine until it reaches an electrode.
Path follow(const Potential& potential, Complex P) {
  const auto direction_at = [&](Complex Q, bool& flows) -> Complex {
    const FieldPoint point = potential.at(Q);
    const double size = std::abs(point.gradient);
    flows = point.place.has_voltage() && size > 0;
    return flows ? -point.gradient / size : 0;
  };

  Path path{P};
  bool flows = true;
  Complex k1 = direction_at(P, flows);
  if (!flows) return {};

  const double shortest = settings::field_line_error;
  double h = settings::field_line_step / 4;
  for (int step = 0; step < settings::field_line_maximum_steps; ++step) {
    const Complex k2 = direction_at(P + h / 2 * k1, flows);
    const Complex k3 = flows ? direction_at(P + 3 * h / 4 * k2, flows) : 0;
    const Complex next = P + h * (2.0 / 9 * k1 + 1.0 / 3 * k2 + 4.0 / 9 * k3);
    const Complex k4 = flows ? direction_at(next, flows) : 0;
    if (!flows) {  // the step ended in an electrode or beyond a wall
      if (h > 50 * shortest) {
        h /= 4;
        continue;
      }
      if (const auto end = boundary_ahead(potential.geometry(), P, k1, 2 * h)) add_piece(path, k1, *end, k1);
      return path;
    }
    const double error = h * std::abs(-5.0 / 72 * k1 + 1.0 / 12 * k2 + 1.0 / 9 * k3 - 1.0 / 8 * k4);
    if (error <= settings::field_line_error || h <= shortest) {
      add_piece(path, k1, next, k4);
      P = next;
      k1 = k4;
    }
    h *= std::clamp(0.9 * std::cbrt(settings::field_line_error / (error + 1e-300)), 0.2, 3.0);
    h = std::clamp(h, shortest, settings::field_line_step);
  }
  return path;
}

}  // namespace

std::vector<Path> field_lines(const Potential& potential, int count) {
  if (count <= 0) return {};
  std::vector<Complex> starts;
  const auto add_starts = [&](const CurrentSources& sources, int lines) {
    for (int i = 0; i < lines; ++i) starts.push_back(sources.point_at_current((i + 0.5) / lines * sources.total()));
  };

  const CurrentSources supply = sources_of(potential, [](Condition condition, int) { return condition == Condition::Supply; });
  if (supply.total() <= 0) return {};
  add_starts(supply, count);

  const double current_per_line = supply.total() / count;
  const int electrodes = static_cast<int>(potential.boundary().electrode_voltage.size());
  for (int electrode = 0; electrode < electrodes; ++electrode) {
    const CurrentSources leaving = sources_of(potential, [&](Condition condition, int index) { return condition == Condition::Floating && index == electrode; });
    add_starts(leaving, static_cast<int>(std::lround(leaving.total() / current_per_line)));
  }

  std::vector<Path> lines(starts.size());
  parallel_for(static_cast<int>(starts.size()), 1, [&](int i) { lines[i] = follow(potential, starts[i]); });
  std::erase_if(lines, [](const Path& line) { return line.size() < 4; });
  return lines;
}

}  // namespace thbem
