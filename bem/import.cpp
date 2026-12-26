#include "bem/import.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>

#include "bem/export.hpp"
#include "core/error.hpp"
#include "core/model/curve.hpp"
#include "core/model/outline.hpp"

namespace thbem {
namespace {

/// Straight line between two points of the file, as part of a boundary.
struct Side {
  int from = 0, to = 0;
  int domain = 0;       // index in the document
  int neighbour = -1;   // domain on the other side
  int line = 0;         // of the boundary in the file
  std::string plugin;
  std::optional<BemDocument::Material> material;
};

using Chain = std::vector<Side>;  // closed

[[noreturn]] void unsupported(int line, const std::string& message) { throw Error("unsupported", "Line " + std::to_string(line) + ": " + message); }

class Importer {
 public:
  explicit Importer(const BemDocument& document) : document_(document) {}

  Model run() {
    read_sides();
    find_neighbours();
    find_water();
    add_trough();
    for (std::size_t domain = 0; domain < document_.domains.size(); ++domain)
      if (static_cast<int>(domain) != water_) add_region(static_cast<int>(domain));
    add_holes();
    return std::move(model_);
  }

 private:
  Complex point(int id) const { return document_.points.at(id); }

  std::vector<Complex> points(const Chain& chain) const {
    std::vector<Complex> result;
    for (const Side& side : chain) result.push_back(point(side.from));
    return result;
  }

  // --- From segments to closed chains ---

  void read_sides() {
    for (std::size_t i = 0; i < document_.domains.size(); ++i) {
      const BemDocument::Domain& domain = document_.domains[i];
      if (domain.id < 0) unsupported(domain.line, "The space outside the trough cannot be calculated.");
      if (domain.constant <= 0) unsupported(domain.line, "The conductivity must be positive.");
      for (const BemDocument::Boundary& boundary : domain.boundaries) {
        for (int signed_id : boundary.segments) {
          const BemDocument::Segment& segment = document_.segments.at(std::abs(signed_id));
          std::vector<int> vertices = segment.vertices;
          if (signed_id < 0) std::reverse(vertices.begin(), vertices.end());
          for (std::size_t k = 0; k + 1 < vertices.size(); ++k) {
            Side side{vertices[k], vertices[k + 1], static_cast<int>(i), -1, boundary.line, boundary.plugin, {}};
            const auto material = boundary.materials.find(segment.material);
            if (material != boundary.materials.end()) side.material = material->second;
            sides_.push_back(side);
          }
        }
      }
    }
  }

  void find_neighbours() {
    for (Side& side : sides_)
      for (const Side& other : sides_)
        if (side.from == other.to && side.to == other.from) side.neighbour = other.domain;
  }

  /// Joins sides to closed chains, whatever their order is.
  std::vector<Chain> chains(std::vector<Side> sides) const {
    std::vector<Chain> result;
    while (!sides.empty()) {
      Chain chain{sides.front()};
      sides.erase(sides.begin());
      while (chain.back().to != chain.front().from) {
        const auto next = std::find_if(sides.begin(), sides.end(), [&](const Side& side) { return side.from == chain.back().to; });
        if (next == sides.end()) unsupported(chain.back().line, "The boundary is not closed.");
        chain.push_back(*next);
        sides.erase(next);
      }
      result.push_back(chain);
    }
    return result;
  }

  template <class Condition>
  std::vector<Side> sides_where(Condition condition) const {
    std::vector<Side> result;
    std::copy_if(sides_.begin(), sides_.end(), std::back_inserter(result), condition);
    return result;
  }

  double area(const Chain& chain) const { return signed_area(closed_polygon(points(chain))); }

  /// The water is the domain with the largest outer boundary.
  void find_water() {
    double largest = 0;
    for (std::size_t domain = 0; domain < document_.domains.size(); ++domain) {
      for (const Chain& chain : chains(sides_where([&](const Side& side) { return side.domain == static_cast<int>(domain); }))) {
        if (area(chain) <= largest) continue;
        largest = area(chain);
        water_ = static_cast<int>(domain);
      }
    }
    if (largest == 0) unsupported(document_.domains[0].line, "The domains have no counterclockwise outer boundary.");
  }

  // --- Boundary conditions ---

  enum class Kind { Insulated, Voltage, Unknown };
  struct Condition {
    Kind kind;
    double voltage = 0;
    bool operator==(const Condition&) const = default;
  };

  static Condition condition_of(const Side& side) {
    if (!side.plugin.empty()) return {Kind::Unknown};
    if (!side.material) unsupported(side.line, "A part of the boundary has no condition under .materials:.");
    const BemDocument::Material& c = *side.material;
    if (c.c1 == 0 && c.c0 != 0) return {Kind::Voltage, c.cr / c.c0};
    if (c.c0 == 0 && c.c1 != 0 && c.cr == 0) return {Kind::Insulated};
    return {Kind::Unknown};
  }

  Electrode supply(const Condition& condition, std::variant<EdgePlacement, Shape> place) {
    Electrode electrode{"supply" + std::to_string(++supplies_), Role::Supply, std::nullopt, std::move(place)};
    if (condition.kind == Kind::Voltage) electrode.voltage = condition.voltage;
    return electrode;
  }

  Electrode measure(std::variant<EdgePlacement, Shape> place) { return {"probe" + std::to_string(++measures_), Role::Measure, std::nullopt, std::move(place)}; }

  double relative_conductivity(int domain) const { return document_.domains[domain].constant / document_.domains[water_].constant; }
  bool is_metal(int domain) const { return relative_conductivity(domain) >= metal_conductivity * (1 - 1e-9); }

  // --- Trough ---

  /// Borders between domains do not count here, so strips of metal on the wall belong to the inside.
  void add_trough() {
    outlines_ = chains(sides_where([](const Side& side) { return side.neighbour < 0; }));
    const auto outer = std::max_element(outlines_.begin(), outlines_.end(), [&](const Chain& a, const Chain& b) { return area(a) < area(b); });
    if (outer == outlines_.end() || area(*outer) <= 0) unsupported(document_.domains[water_].line, "The water has no outer wall.");
    Chain wall = *outer;
    outlines_.erase(outer);

    // Start at a real corner, then collect the real corners: points on a straight wall are only ends of electrodes.
    const auto is_corner = [&](std::size_t i) {
      const Side &before = wall[(i + wall.size() - 1) % wall.size()], &after = wall[i];
      const Complex d1 = point(before.to) - point(before.from), d2 = point(after.to) - point(after.from);
      return std::abs(std::arg(d2 / d1)) > 1e-7;
    };
    std::size_t first = 0;
    while (!is_corner(first)) ++first;
    std::rotate(wall.begin(), wall.begin() + first, wall.end());
    std::vector<Complex> corner;
    std::vector<int> side_number;  // per element of wall
    for (std::size_t i = 0; i < wall.size(); ++i) {
      if (is_corner(i)) corner.push_back(point(wall[i].from));
      side_number.push_back(static_cast<int>(corner.size()));
    }
    model_.trough = PolygonTrough{corner};
    if (const auto rectangle = as_rectangle(corner)) {
      model_.trough = rectangle->first;
      for (int& number : side_number) number = (number - 1 + rectangle->second) % 4 + 1;
    }

    // Neighbouring pieces with the same condition on the same side are one electrode.
    for (std::size_t i = 0; i < wall.size();) {
      const bool metal = wall[i].domain != water_;
      if (metal && !is_metal(wall[i].domain)) unsupported(wall[i].line, "An obstacle touches the wall of the trough.");
      const Condition condition = condition_of(wall[i]);
      const Complex from = point(wall[i].from);
      std::size_t end = i;
      while (end < wall.size() && side_number[end] == side_number[i] && wall[end].domain == wall[i].domain && condition_of(wall[end]) == condition) ++end;
      const Complex to = point(wall[end - 1].to);
      if (metal) add_metal_on_wall(wall[i].domain, side_number[i], from, to);
      else if (condition.kind != Kind::Insulated) model_.electrodes.push_back(supply(condition, placement(side_number[i], from, to)));
      i = end;
    }
  }

  /// Rectangle and the number of quarter turns between the first corner given and the lower left one.
  static std::optional<std::pair<RectangleTrough, int>> as_rectangle(const std::vector<Complex>& corner) {
    if (corner.size() != 4) return std::nullopt;
    const Bounds size = bounds(PolygonTrough{corner});
    const RectangleTrough rectangle{size.width, size.height, size.center};
    const std::vector<Complex> expected = corners(rectangle);
    for (int turn = 0; turn < 4; ++turn) {
      bool same = true;
      for (int i = 0; i < 4; ++i) same = same && std::abs(corner[i] - expected[(i + turn) % 4]) < 1e-9 * size.longer_side();
      if (same) return std::pair{rectangle, turn};
    }
    return std::nullopt;
  }

  EdgePlacement placement(int side, Complex from, Complex to) const {
    const std::vector<Complex> corner = corners(model_.trough);
    const Complex start = corner[side - 1], end = corner[side % corner.size()];
    const double side_length = std::abs(end - start);
    if (std::abs(from - to) > side_length * (1 - 1e-9)) return {side, 0, std::nullopt};
    const bool backwards = std::holds_alternative<RectangleTrough>(model_.trough) && side >= 3;
    const double center = std::abs((from + to) / 2.0 - start) - side_length / 2;
    return {side, rounded(backwards ? -center : center), rounded(std::abs(from - to))};
  }

  /// Without the rounding errors of the differences, so that people see 2 and not 1.9999999999999996.
  double rounded(double value) const {
    const double digits = std::pow(10, 11 - std::ceil(std::log10(bounds(model_.trough).longer_side())));
    return std::round(value * digits) / digits;
  }

  /// The strip may continue around a corner by its own thickness; only its longest side is the electrode.
  void add_metal_on_wall(int domain, int side, Complex from, Complex to) {
    double longest = 0;
    for (const Side& other : sides_)
      if (other.domain == domain && other.neighbour < 0) longest = std::max(longest, std::abs(point(other.to) - point(other.from)));
    if (std::abs(to - from) < longest) return;
    model_.electrodes.push_back(measure(placement(side, from, to)));
    on_wall_.push_back(domain);
  }

  // --- Bodies ---

  Shape shape_of(const Chain& chain) const {
    std::vector<Complex> corner = points(chain);
    if (area(chain) < 0) std::reverse(corner.begin(), corner.end());
    if (const auto circle = as_circle(corner)) return *circle;
    return PolygonShape{corner};
  }

  /// A circle through all corners, if there are enough of them (section "Import der Geometrie").
  static std::optional<CircleShape> as_circle(const std::vector<Complex>& corner) {
    if (corner.size() < 16) return std::nullopt;
    // Least squares for |P|^2 = 2 center · P + constant, with P relative to the mean of all corners
    Complex mean = 0;
    for (Complex P : corner) mean += P / static_cast<double>(corner.size());
    double xx = 0, xy = 0, yy = 0;
    Complex right = 0;
    for (Complex P : corner) {
      const Complex d = P - mean;
      xx += d.real() * d.real(), xy += d.real() * d.imag(), yy += d.imag() * d.imag();
      right += std::norm(d) * d / 2.0;
    }
    const double determinant = xx * yy - xy * xy;
    if (determinant <= 0) return std::nullopt;
    const Complex center = mean + Complex(yy * right.real() - xy * right.imag(), xx * right.imag() - xy * right.real()) / determinant;
    double radius = 0;
    for (Complex P : corner) radius += std::abs(P - center) / static_cast<double>(corner.size());
    for (std::size_t i = 0; i < corner.size(); ++i) {
      if (std::abs(std::abs(corner[i] - center) - radius) > radius / 1000) return std::nullopt;
      if (std::abs(std::arg((corner[(i + 1) % corner.size()] - center) / (corner[i] - center))) > 30.001 * pi / 180) return std::nullopt;
    }
    const auto clean = [&](double value) { return std::round(value / radius * 1e10) / 1e10 * radius; };
    return CircleShape{{clean(center.real()), clean(center.imag())}, radius};
  }

  void add_region(int domain) {
    if (std::find(on_wall_.begin(), on_wall_.end(), domain) != on_wall_.end()) return;
    const std::vector<Side> own = sides_where([&](const Side& side) { return side.domain == domain; });
    for (const Side& side : own)
      if (side.neighbour != water_) unsupported(side.line, "Only obstacles that are completely surrounded by water are possible.");
    const std::vector<Chain> loops = chains(own);
    if (loops.size() != 1) unsupported(document_.domains[domain].line, "Obstacles with holes are not possible.");
    if (is_metal(domain)) model_.electrodes.push_back(measure(shape_of(loops[0])));
    else model_.obstacles.push_back({"obstacle" + std::to_string(++obstacles_), shape_of(loops[0]), relative_conductivity(domain)});
  }

  /// The remaining boundaries without a neighbour are electrodes and insulating bodies in the water.
  void add_holes() {
    for (const Chain& chain : outlines_) {
      const Condition condition = condition_of(chain[0]);
      for (const Side& side : chain) {
        if (side.domain != water_) unsupported(side.line, "Only obstacles that are completely surrounded by water are possible.");
        if (!(condition_of(side) == condition)) unsupported(side.line, "Different conditions on the same body are not possible.");
      }
      if (condition.kind == Kind::Insulated) model_.obstacles.push_back({"obstacle" + std::to_string(++obstacles_), shape_of(chain), 0});
      else model_.electrodes.push_back(supply(condition, shape_of(chain)));
    }
  }

  const BemDocument& document_;
  Model model_;
  std::vector<Side> sides_;
  std::vector<Chain> outlines_;  // closed chains of sides that are no border between domains
  std::vector<int> on_wall_;     // domains that became electrodes on the wall
  int water_ = 0;
  int supplies_ = 0, measures_ = 0, obstacles_ = 0;
};

}  // namespace

Model import_document(const BemDocument& document) { return Importer(document).run(); }

}  // namespace thbem
