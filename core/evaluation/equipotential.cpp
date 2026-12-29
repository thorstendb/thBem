#include "core/evaluation/equipotential.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>

#include "core/parallel.hpp"

namespace thbem {
namespace {

/// Positions on the grid are counted in units of the smallest possible cell.
constexpr int coarse_cell = 1 << settings::maximum_refinements;
constexpr int boundary_cell = 1 << (settings::maximum_refinements - settings::boundary_refinements);

struct Node {
  Complex P;
  FieldPoint value;

  bool valid() const { return value.place.has_voltage(); }
};

struct Cell {
  int x = 0, y = 0;  // lower left corner
  int size = 0;
  bool cut = false;  // contains a boundary
};

/// A side of a cell, or a part of it if the neighbour is finer, with the points where lines cross it.
struct GridEdge {
  int from = 0, to = 0;        // nodes
  int first_level = 0;         // levels first_level … first_level + count - 1 cross it
  int count = 0;
  int first_crossing = 0;
};

struct Crossing {
  Complex P;
  Complex gradient;
};

constexpr int open_end = -1;  // the line ends inside the cell, at a wall

/// Piece of a line inside one cell.
struct Segment {
  std::array<int, 2> crossing;       // or open_end
  std::array<Complex, 2> direction;  // of the line at both ends, from the first to the second
  int level = 0;
  bool cut = false;
};

/// Whether the straight line from a to b passes through the inside of a square.
bool passes_through(Complex a, Complex b, Complex center, double half) {
  double from = 0, to = 1;
  const auto clip = [&](double start, double change) {  // |start + t change| < half
    if (change == 0) return std::abs(start) < half;
    const double t1 = (-half - start) / change, t2 = (half - start) / change;
    from = std::max(from, std::min(t1, t2));
    to = std::min(to, std::max(t1, t2));
    return from < to;
  };
  return clip(a.real() - center.real(), b.real() - a.real()) && clip(a.imag() - center.imag(), b.imag() - a.imag());
}

class LineFinder {
 public:
  LineFinder(const Potential& potential, double reference, double spacing, VoltageRange range)
      : potential_(potential), geometry_(potential.geometry()), reference_(reference), spacing_(spacing), range_(range),
        columns_(cells_along(geometry_.width)), rows_(cells_along(geometry_.height)) {}

  std::vector<Equipotential> run() {
    find_levels();
    if (last_level_ < first_level_) return {};
    refine_grid();
    find_crossings();
    find_segments();
    return connect();
  }

 private:
  // --- Voltages of the lines ---

  double voltage_of(int level) const { return reference_ + level * spacing_; }

  void find_levels() {
    // The lines of the lowest and the highest voltage are the electrodes themselves.
    const double margin = 1e-6 * spacing_;
    first_level_ = static_cast<int>(std::ceil((range_.lowest + margin - reference_) / spacing_));
    last_level_ = static_cast<int>(std::floor((range_.highest - margin - reference_) / spacing_));
  }

  /// Every point is on one of two sides of a line. The tolerance avoids lines jumping around nodes on them.
  bool above(double voltage, int level) const { return voltage - voltage_of(level) > -settings::crossing_accuracy * spacing_; }

  // --- Step 1 and 2: grid ---

  static int cells_along(double length) { return std::max(1, static_cast<int>(std::lround(settings::grid_cells * length))); }

  Complex position(int x, int y) const {
    const Complex P((static_cast<double>(x) / (columns_ * coarse_cell) - 0.5) * geometry_.width,
                    (static_cast<double>(y) / (rows_ * coarse_cell) - 0.5) * geometry_.height);
    return P * (1 - 2 * settings::boundary_offset);  // off the wall of the trough, into the water
  }

  static std::uint64_t key(int first, int second) { return static_cast<std::uint64_t>(first) << 32 | static_cast<std::uint32_t>(second); }

  int find_node(int x, int y) const {
    const auto found = node_at_.find(key(x, y));
    return found == node_at_.end() ? -1 : found->second;
  }

  /// Corners counterclockwise from the lower left.
  std::array<int, 4> corners_of(const Cell& cell) const {
    return {find_node(cell.x, cell.y), find_node(cell.x + cell.size, cell.y), find_node(cell.x + cell.size, cell.y + cell.size), find_node(cell.x, cell.y + cell.size)};
  }

  void refine_grid() {
    std::vector<Cell> pending;
    for (int column = 0; column < columns_; ++column)
      for (int row = 0; row < rows_; ++row) pending.push_back({column * coarse_cell, row * coarse_cell, coarse_cell});

    while (!pending.empty()) {
      add_nodes(pending);
      std::vector<char> divide(pending.size());
      parallel_for(static_cast<int>(pending.size()), 64, [&](int i) { divide[i] = must_be_divided(pending[i]); });
      std::vector<Cell> next;
      for (std::size_t i = 0; i < pending.size(); ++i) {
        const Cell& cell = pending[i];
        const int half = cell.size / 2;
        if (!divide[i]) cells_.push_back(cell);
        else for (const auto& [x, y] : {std::pair{0, 0}, {half, 0}, {0, half}, {half, half}}) next.push_back({cell.x + x, cell.y + y, half});
      }
      pending = std::move(next);
    }
  }

  void add_nodes(const std::vector<Cell>& cells) {
    const std::size_t known = nodes_.size();
    for (const Cell& cell : cells) {
      for (const auto& [x, y] : {std::pair{0, 0}, {cell.size, 0}, {0, cell.size}, {cell.size, cell.size}}) {
        const bool is_new = node_at_.emplace(key(cell.x + x, cell.y + y), static_cast<int>(nodes_.size())).second;
        if (is_new) nodes_.push_back({position(cell.x + x, cell.y + y), {}});
      }
    }
    parallel_for(static_cast<int>(nodes_.size() - known), 8, [&](int i) { nodes_[known + i].value = potential_.at(nodes_[known + i].P); });
  }

  bool must_be_divided(Cell& cell) const {
    cell.cut = contains_boundary(cell);
    if (cell.cut && cell.size > boundary_cell) return true;
    if (cell.size == 1) return false;
    const std::array<int, 4> corners = corners_of(cell);
    for (int i = 0; i < 4; ++i) {
      for (int j = i + 1; j < 4; ++j) {
        const Node &first = nodes_[corners[i]], &second = nodes_[corners[j]];
        if (!(first.value.place == second.value.place) || first.value.place.kind == Place::Kind::Electrode || !first.valid()) continue;
        const double expected = dot(0.5 * (first.value.gradient + second.value.gradient), second.P - first.P);
        if (std::abs(second.value.voltage - first.value.voltage - expected) > settings::refinement_limit * spacing_) return true;
      }
    }
    return false;
  }

  bool contains_boundary(const Cell& cell) const {
    const Complex low = position(cell.x, cell.y), high = position(cell.x + cell.size, cell.y + cell.size), center = 0.5 * (low + high);
    const double half = std::max(high.real() - low.real(), high.imag() - low.imag()) / 2 * (1 - 1e-6);
    const double reach = half * std::numbers::sqrt2;
    for (const CircleEdge& edge : geometry_.circles)
      if (std::abs(std::abs(center - edge.circle.center) - edge.circle.radius) < reach || std::abs(center - edge.circle.center) < reach) return true;
    for (const Loop& loop : geometry_.loops) {
      if (geometry_.edges[loop.first].condition == Condition::Window) continue;
      if (center.real() < loop.low.real() - half || center.real() > loop.high.real() + half || center.imag() < loop.low.imag() - half || center.imag() > loop.high.imag() + half) continue;
      for (int i = loop.first; i < loop.first + loop.count; ++i) {
        const Curve& curve = geometry_.edges[i].curve;
        if (curve.is_arc() ? distance(center, curve) < reach : passes_through(curve.a, curve.b, center, half)) return true;
      }
    }
    return false;
  }

  // --- Step 3: points where the lines cross the grid ---

  /// Calls each(from, to) for all nodes around a cell. Sides are divided where the neighbour is finer, so that
  /// both sides see the same points.
  template <class Each>
  void walk_around(const Cell& cell, Each each) const {
    const int x0 = cell.x, y0 = cell.y, x1 = cell.x + cell.size, y1 = cell.y + cell.size;
    walk_side(x0, y0, x1, y0, each);
    walk_side(x1, y0, x1, y1, each);
    walk_side(x1, y1, x0, y1, each);
    walk_side(x0, y1, x0, y0, each);
  }

  template <class Each>
  void walk_side(int x0, int y0, int x1, int y1, Each each) const {
    if (std::abs(x1 - x0) + std::abs(y1 - y0) > 1) {
      const int x = (x0 + x1) / 2, y = (y0 + y1) / 2;
      if (find_node(x, y) >= 0) {
        walk_side(x0, y0, x, y, each);
        walk_side(x, y, x1, y1, each);
        return;
      }
    }
    each(find_node(x0, y0), find_node(x1, y1));
  }

  void find_crossings() {
    for (const Cell& cell : cells_) walk_around(cell, [&](int from, int to) { add_edge(std::min(from, to), std::max(from, to)); });
    std::vector<std::pair<int, int>> tasks;  // edge and level of every crossing
    for (std::size_t i = 0; i < edges_.size(); ++i)
      for (int k = 0; k < edges_[i].count; ++k) tasks.emplace_back(static_cast<int>(i), edges_[i].first_level + k);
    crossings_.resize(tasks.size());
    parallel_for(static_cast<int>(tasks.size()), 8, [&](int i) {
      const GridEdge& edge = edges_[tasks[i].first];
      crossings_[i] = find_crossing(nodes_[edge.from], nodes_[edge.to], voltage_of(tasks[i].second));
    });
  }

  void add_edge(int from, int to) {
    const Node &a = nodes_[from], &b = nodes_[to];
    if (!a.valid() || !b.valid()) return;
    if (!edge_between_.emplace(key(from, to), static_cast<int>(edges_.size())).second) return;
    const auto [first, last] = levels_between(a.value.voltage, b.value.voltage);
    edges_.push_back({from, to, first, last - first + 1, crossing_count_});
    crossing_count_ += last - first + 1;
  }

  /// First and last level that separates two voltages; last = first - 1 if there is none.
  std::pair<int, int> levels_between(double one, double other) const {
    const double low = std::min(one, other), high = std::max(one, other);
    int first = std::max(first_level_, static_cast<int>(std::floor((low - reference_) / spacing_)));
    while (first <= last_level_ && above(low, first)) ++first;
    int last = first - 1;
    while (last < last_level_ && above(high, last + 1)) ++last;
    return {first, last};
  }

  /// Point between two nodes with the given voltage.
  Crossing find_crossing(const Node& a, const Node& b, double voltage) const {
    const Complex d = b.P - a.P;
    const double accuracy = settings::crossing_accuracy * spacing_;
    double low = 0, high = 1, f_low = a.value.voltage - voltage, f_high = b.value.voltage - voltage;
    // If an electrode has just this voltage, its surface is the line.
    if (std::abs(f_low) <= accuracy) return on_node(a, b);
    if (std::abs(f_high) <= accuracy) return on_node(b, a);

    const bool smooth = a.value.place == b.value.place;  // otherwise there is a kink in between
    const auto between = [&] { return std::clamp((low * f_high - high * f_low) / (f_high - f_low), low, high); };
    double t = smooth ? cubic_root(f_low, f_high, dot(a.value.gradient, d), dot(b.value.gradient, d)) : between();
    Crossing crossing;
    for (int step = 0; step < 40; ++step) {
      const FieldPoint point = potential_.at(a.P + t * d);
      crossing = {a.P + t * d, point.gradient};
      const double f = point.voltage - voltage;
      if (!(std::abs(f) > accuracy) || high - low < 1e-12) break;  // also ends in the tip of an insulating body
      // Regula falsi in the Illinois variant keeps the crossing between low and high …
      if ((f > 0) == (f_low > 0)) low = t, f_low = f, f_high /= 2;
      else high = t, f_high = f, f_low /= 2;
      // … and Newton's method is faster where it works.
      const double newton = t - f / dot(point.gradient, d);
      t = smooth && newton > low && newton < high ? newton : between();
    }
    return crossing;
  }

  Crossing on_node(const Node& node, const Node& other) const {
    if (node.value.place.kind != Place::Kind::Electrode || node.value.place == other.value.place) return {node.P, node.value.gradient};
    const Complex d = node.P - other.P;
    const std::optional<Complex> surface = boundary_ahead(geometry_, other.P, d / std::abs(d), std::abs(d));
    const Complex P = surface.value_or(node.P);
    return {P, potential_.at(P - 1e-6 * d).gradient};
  }

  /// Zero between 0 and 1 of the polynomial of third degree with the given values and slopes at 0 and 1.
  static double cubic_root(double f0, double f1, double slope0, double slope1) {
    double low = 0, high = 1, t = f0 / (f0 - f1);
    for (int step = 0; step < 8; ++step) {
      const double c2 = 3 * (f1 - f0) - 2 * slope0 - slope1, c3 = 2 * (f0 - f1) + slope0 + slope1;
      const double f = f0 + t * (slope0 + t * (c2 + t * c3)), slope = slope0 + t * (2 * c2 + t * 3 * c3);
      if ((f > 0) == (f0 > 0)) low = t;
      else high = t;
      const double newton = t - f / slope;
      t = newton > low && newton < high ? newton : (low + high) / 2;
    }
    return t;
  }

  // --- Step 3: pieces of the lines inside the cells ---

  void find_segments() {
    std::vector<std::vector<Segment>> found(cells_.size());
    parallel_for(static_cast<int>(cells_.size()), 16, [&](int i) { found[i] = segments_in(cells_[i]); });
    for (const std::vector<Segment>& segments : found) segments_.insert(segments_.end(), segments.begin(), segments.end());
  }

  std::vector<Segment> segments_in(const Cell& cell) const {
    std::vector<int> ring;  // nodes around the cell
    double low = std::numeric_limits<double>::infinity(), high = -low;
    walk_around(cell, [&](int from, int) {
      ring.push_back(from);
      if (!nodes_[from].valid()) return;
      low = std::min(low, nodes_[from].value.voltage);
      high = std::max(high, nodes_[from].value.voltage);
    });
    if (!(low < high)) return {};

    std::vector<Segment> segments;
    const auto [first, last] = levels_between(low, high);
    for (int level = first; level <= last; ++level) {
      // Crossings around the cell and, for each, the side of the line behind it.
      std::vector<int> crossings;
      std::vector<bool> side_behind;
      const std::size_t start = std::find_if(ring.begin(), ring.end(), [&](int node) { return nodes_[node].valid(); }) - ring.begin();
      int previous = ring[start];
      bool gap = false;  // there were invalid nodes since the previous one
      for (std::size_t i = 1; i <= ring.size(); ++i) {
        const int node = ring[(start + i) % ring.size()];
        if (!nodes_[node].valid()) {
          gap = true;
          continue;
        }
        const bool side = above(nodes_[node].value.voltage, level);
        if (side != above(nodes_[previous].value.voltage, level)) {
          crossings.push_back(gap ? open_end : crossing_between(previous, node, level));
          side_behind.push_back(side);
        }
        previous = node;
        gap = false;
      }
      if (crossings.empty()) continue;

      // With more than two crossings the center decides which ones belong together.
      bool center_side = false;
      if (crossings.size() > 2) {
        const FieldPoint center = potential_.at(0.5 * (position(cell.x, cell.y) + position(cell.x + cell.size, cell.y + cell.size)));
        center_side = center.place.has_voltage() && above(center.voltage, level);
      }
      for (std::size_t i = 0; i < crossings.size(); ++i) {
        if (side_behind[i] == center_side) continue;
        const int one = crossings[i], other = crossings[(i + 1) % crossings.size()];
        if (one == open_end && other == open_end) continue;
        segments.push_back(make_segment(one, other, level, cell.cut));
      }
    }
    return segments;
  }

  int crossing_between(int one, int other, int level) const {
    const GridEdge& edge = edges_[edge_between_.at(key(std::min(one, other), std::max(one, other)))];
    return edge.first_crossing + level - edge.first_level;
  }

  Segment make_segment(int one, int other, int level, bool cut) const {
    Segment segment{{one, other}, {}, level, cut};
    if (one == open_end || other == open_end) return segment;
    const Crossing &a = crossings_[one], &b = crossings_[other];
    const Complex chord = b.P - a.P;
    if (std::abs(chord) < settings::same_point) return segment;
    // At a boundary the line has a kink, so the direction must be taken from the side of this cell.
    segment.direction[0] = direction(cut ? potential_.at(a.P + 1e-3 * chord).gradient : a.gradient, chord);
    segment.direction[1] = direction(cut ? potential_.at(b.P - 1e-3 * chord).gradient : b.gradient, chord);
    return segment;
  }

  /// The line runs at right angles to the field, in the direction of the chord.
  static Complex direction(Complex gradient, Complex chord) {
    const Complex straight = chord / std::abs(chord);
    if (std::abs(gradient) == 0) return straight;
    const Complex along = Complex(0, 1) * gradient / std::abs(gradient);
    const double agreement = dot(along, straight);
    if (std::abs(agreement) < 0.3) return straight;
    return agreement > 0 ? along : -along;
  }

  // --- Step 4: connecting the pieces ---

  std::vector<Equipotential> connect() {
    segments_at_.assign(crossings_.size(), {-1, -1});
    for (std::size_t i = 0; i < segments_.size(); ++i)
      for (int crossing : segments_[i].crossing)
        if (crossing != open_end) (segments_at_[crossing][0] < 0 ? segments_at_[crossing][0] : segments_at_[crossing][1]) = static_cast<int>(i);
    used_.assign(segments_.size(), false);

    std::vector<Equipotential> lines;
    const auto add_line = [&](int first_segment, int start) {
      Path path = follow(first_segment, start);
      if (path.size() >= 4) lines.push_back({segments_[first_segment].level * spacing_, std::move(path)});
    };
    // First the lines with two ends, then the closed ones.
    for (std::size_t i = 0; i < segments_.size(); ++i) {
      if (used_[i]) continue;
      for (int crossing : segments_[i].crossing)
        if (!used_[i] && (crossing == open_end || segments_at_[crossing][1] < 0)) add_line(static_cast<int>(i), crossing);
    }
    for (std::size_t i = 0; i < segments_.size(); ++i)
      if (!used_[i]) add_line(static_cast<int>(i), segments_[i].crossing[0]);
    std::stable_sort(lines.begin(), lines.end(), [](const Equipotential& a, const Equipotential& b) { return a.voltage < b.voltage; });
    return lines;
  }

  /// Path from the crossing `start` of a segment to the end of the line, or around it.
  Path follow(int segment_index, int start) {
    Path path;
    if (start != open_end) path.push_back(crossings_[start].P);
    int from = start;
    while (segment_index >= 0 && !used_[segment_index]) {
      used_[segment_index] = true;
      const Segment& segment = segments_[segment_index];
      const bool forwards = segment.crossing[0] == from;
      const int to = segment.crossing[forwards ? 1 : 0];
      if (from == open_end) {
        path.push_back(crossings_[to].P);
        extend_start(path, segment, to);
      } else if (to == open_end) {
        extend_end(path, segment.level);
        break;
      } else if (std::abs(crossings_[to].P - path.back()) >= settings::same_point) {
        const Complex at_start = forwards ? segment.direction[0] : -segment.direction[1];
        const Complex at_end = forwards ? segment.direction[1] : -segment.direction[0];
        add_piece(path, at_start, crossings_[to].P, at_end);
      }
      from = to;
      const std::array<int, 2>& next = segments_at_[to];
      segment_index = next[0] == segment_index ? next[1] : next[0];
    }
    return path;
  }

  /// A line that ends at a wall inside a cell is continued to the point of the wall that has its voltage.
  /// The cells there are tiny, so it is close.
  static constexpr double longest_extension = 3.0 / (settings::grid_cells * (coarse_cell / boundary_cell));

  std::optional<Complex> point_on_wall(Complex P, int level) const {
    std::vector<Curve> walls;  // the nearest one first; at a corner it can be the wrong one
    const auto consider = [&](Condition condition, const Curve& curve) {
      if (condition == Condition::Insulated && distance(P, curve) < longest_extension) walls.push_back(curve);
    };
    for (const Edge& edge : geometry_.edges) consider(edge.condition, edge.curve);
    for (const CircleEdge& edge : geometry_.circles) consider(edge.condition, make_arc(edge.circle.center, edge.circle.radius, 0, 2 * pi));
    std::sort(walls.begin(), walls.end(), [&](const Curve& a, const Curve& b) { return distance(P, a) < distance(P, b); });
    for (const Curve& wall : walls)
      if (const auto point = point_on_wall(P, wall, level)) return point;
    return std::nullopt;
  }

  std::optional<Complex> point_on_wall(Complex P, const Curve& wall, int level) const {
    const double middle = nearest_fraction(wall, P), reach = longest_extension / length(wall);
    double t = middle;
    for (int step = 0; step < 30; ++step) {
      const FieldPoint point = potential_.at(point_at(wall, t));
      const double f = point.voltage - voltage_of(level);
      if (std::abs(f) <= settings::crossing_accuracy * spacing_) return point_at(wall, t);
      const double newton = t - f / (dot(point.gradient, tangent_at(wall, t)) * length(wall));
      if (!std::isfinite(newton)) break;
      t = std::clamp(newton, std::max(0.0, middle - reach), std::min(1.0, middle + reach));
    }
    return std::nullopt;
  }

  void extend_end(Path& path, int level) const {
    if (path.size() < 4) return;
    const Complex P = path.back(), d = P - path[path.size() - 2];
    const std::optional<Complex> wall = point_on_wall(P, level);
    if (!wall || std::abs(*wall - P) < settings::same_point || std::abs(d) == 0) return;
    add_piece(path, d / std::abs(d), *wall, direction(potential_.at(*wall).gradient, *wall - P));
  }

  /// The same for the start: from the first crossing backwards to the wall.
  void extend_start(Path& path, const Segment& segment, int first) const {
    const Complex P = path.back();
    const std::optional<Complex> wall = point_on_wall(P, segment.level);
    if (!wall || std::abs(*wall - P) < settings::same_point) return;
    const std::array<int, 2>& around = segments_at_[first];
    const int index = &segments_[around[0]] == &segment ? around[1] : around[0];
    if (index < 0) return;
    const Segment& next = segments_[index];
    const Complex forward = next.crossing[0] == first ? next.direction[0] : -next.direction[1];
    path = {*wall};
    add_piece(path, direction(potential_.at(*wall).gradient, P - *wall), P, std::abs(forward) > 0 ? forward : (P - *wall) / std::abs(P - *wall));
  }

  const Potential& potential_;
  const Geometry& geometry_;
  double reference_, spacing_;
  VoltageRange range_;
  int first_level_ = 0, last_level_ = -1;
  int columns_, rows_;  // of the coarse grid

  std::vector<Node> nodes_;
  std::unordered_map<std::uint64_t, int> node_at_;  // by position
  std::vector<Cell> cells_;
  std::vector<GridEdge> edges_;
  std::unordered_map<std::uint64_t, int> edge_between_;  // by nodes
  int crossing_count_ = 0;
  std::vector<Crossing> crossings_;
  std::vector<Segment> segments_;
  std::vector<std::array<int, 2>> segments_at_;  // the one or two segments at every crossing
  std::vector<bool> used_;
};

}  // namespace

std::vector<Equipotential> equipotentials(const Potential& potential, double reference, double spacing, VoltageRange range) {
  return LineFinder(potential, reference, spacing, range).run();
}

std::vector<Equipotential> equipotentials(const Potential& potential, double reference, double spacing) {
  VoltageRange range{std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
  const auto include = [&](Condition condition, double voltage) {
    if (condition == Condition::Supply) range = {std::min(range.lowest, voltage), std::max(range.highest, voltage)};
  };
  for (const Edge& edge : potential.geometry().edges) include(edge.condition, edge.voltage);
  for (const CircleEdge& circle : potential.geometry().circles) include(circle.condition, circle.voltage);
  return equipotentials(potential, reference, spacing, range);
}

}  // namespace thbem
