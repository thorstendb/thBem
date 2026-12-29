#include <algorithm>

#include "core/model/curve.hpp"
#include "tests/check.hpp"
#include "tests/random.hpp"

using namespace thbem;

static test::Random numbers(7);
static double random(double low, double high) { return numbers.number(low, high); }
static Complex random_point() { return numbers.point(2); }
// One number after the other, because compilers evaluate the arguments of a function in different orders.
static Curve random_curve(bool arc) {
  const Complex first = random_point();
  if (!arc) return make_line(first, random_point());
  const double radius = random(0.2, 1.5), start = random(-4, 4), size = random(0.2, 6), sign = random(-1, 1);
  return make_arc(first, radius, start, start + std::copysign(size, sign));
}

static const int samples = 1500;

TEST(points_and_tangents) {
  const Curve arc = make_arc({1, 1}, 2, 0, pi / 2);
  CHECK_NEAR(std::abs(point_at(arc, 0.5) - (Complex(1, 1) + std::polar(2.0, pi / 4))), 0, 1e-15);
  CHECK_NEAR(length(arc), pi, 1e-15);
  CHECK_NEAR(std::abs(tangent_at(arc, 0) - Complex(0, 1)), 0, 1e-15);
  CHECK_NEAR(std::abs(tangent_at(reversed(arc), 0) - Complex(1, 0)), 0, 1e-15);
  CHECK_NEAR(length(part(arc, 0.25, 0.5)), pi / 4, 1e-15);
  const Curve line = make_line({1, 1}, {4, 5});
  CHECK_NEAR(length(line), 5, 1e-15);
  CHECK_NEAR(std::abs(tangent_at(line, 0.3) - Complex(0.6, 0.8)), 0, 1e-15);
  CHECK_NEAR(length(transformed(arc, {3, 3}, 0.5)), pi / 2, 1e-15);
}

TEST(distance_of_a_point_agrees_with_sampling) {
  for (int i = 0; i < 400; ++i) {
    const Curve curve = random_curve(i % 2);
    const Complex P = random_point();
    double sampled = 1e9;
    for (int k = 0; k <= samples; ++k) sampled = std::min(sampled, std::abs(P - point_at(curve, k / double(samples))));
    const double exact = distance(P, curve);
    CHECK(exact <= sampled + 1e-12);
    CHECK_NEAR(exact, sampled, length(curve) / samples);
    CHECK_NEAR(std::abs(P - point_at(curve, nearest_fraction(curve, P))), exact, 1e-12);
  }
}

TEST(distance_of_two_curves_agrees_with_sampling) {
  int crossing = 0;
  for (int i = 0; i < 600; ++i) {
    const Curve first = random_curve(i % 2), second = random_curve(i % 3 == 0);
    double sampled = 1e9;
    for (int k = 0; k <= samples; ++k) sampled = std::min(sampled, distance(point_at(first, k / double(samples)), second));
    const double exact = distance(first, second);
    crossing += exact == 0;
    CHECK(exact <= sampled + 1e-12);
    CHECK_NEAR(exact, sampled, length(first) / samples);
    CHECK_NEAR(distance(second, first), exact, 1e-12);
    for (Complex P : intersections(first, second)) {
      CHECK_NEAR(distance(P, first), 0, 1e-9);
      CHECK_NEAR(distance(P, second), 0, 1e-9);
    }
  }
  CHECK(crossing > 50 && crossing < 550);  // both cases are tested, about 105 of 600 cross
}

TEST(distance_to_a_circle_agrees_with_sampling) {
  for (int i = 0; i < 400; ++i) {
    const Curve curve = random_curve(i % 2);
    const Circle circle{random_point(), random(0.1, 1.5)};
    double sampled = 1e9;
    for (int k = 0; k <= samples; ++k) sampled = std::min(sampled, std::abs(std::abs(point_at(curve, k / double(samples)) - circle.center) - circle.radius));
    CHECK(distance(curve, circle) <= sampled + 1e-12);
    CHECK_NEAR(distance(curve, circle), sampled, length(curve) / samples);
  }
  CHECK_NEAR(distance(Circle{0, 1}, Circle{3, 1}), 1, 1e-15);
  CHECK_NEAR(distance(Circle{0, 3}, Circle{1, 1}), 1, 1e-15);
  CHECK_NEAR(distance(Circle{0, 1}, Circle{1.5, 1}), 0, 0);
}

TEST(inside_test_agrees_with_the_winding_number) {
  // A closed chain with a convex and a concave arc
  const Curve outer = make_arc(0, 1.5, 0.3, 4.4), inner = make_arc(0, 1, 4.4, 0.3);
  const std::vector<Curve> chain{outer, make_line(outer.b, inner.a), inner, make_line(inner.b, outer.a)};
  for (int i = 0; i < 3000; ++i) {
    const Complex P = random_point();
    double angle = 0;
    for (const Curve& curve : chain)
      for (int k = 0; k < 200; ++k) angle += std::arg((point_at(curve, (k + 1) / 200.0) - P) / (point_at(curve, k / 200.0) - P));
    if (std::min({distance(P, chain[0]), distance(P, chain[1]), distance(P, chain[2]), distance(P, chain[3])}) < 0.01) continue;
    CHECK(is_inside(chain, P) == (std::abs(angle) > pi));
  }
  CHECK_NEAR(signed_area(chain), (1.5 * 1.5 - 1) / 2 * 4.1, 1e-12);
}

TEST(center_of_a_half_circle_lies_on_its_chord) {
  for (int degrees = 0; degrees < 360; degrees += 5) {
    const double start = degrees * pi / 180;
    const Complex center(1, 0.5);
    const Curve outer = make_arc(center, 1.6, start, start + pi), inner = make_arc(center, 1.4, start + pi, start);
    const std::vector<Curve> chain{outer, make_line(outer.b, inner.a), inner, make_line(inner.b, outer.a)};
    CHECK(!is_inside(chain, center));
    CHECK(!is_inside({chain[2], make_line(inner.b, inner.a)}, center + std::polar(0.5, start - pi / 2)));
    CHECK(is_inside(chain, center + std::polar(1.5, start + 1)));
  }
}

TEST(rays) {
  CHECK_NEAR(*ray_hit({0, 0}, {1, 0}, make_line({2, -1}, {2, 1})), 2, 1e-15);
  CHECK(!ray_hit({0, 0}, {-1, 0}, make_line({2, -1}, {2, 1})));
  CHECK(!ray_hit({0, 2}, {1, 0}, make_line({2, -1}, {2, 1})));
  CHECK_NEAR(*ray_hit({0, 0}, {1, 0}, Circle{{3, 0}, 1}), 2, 1e-15);
  CHECK_NEAR(*ray_hit({0, 0}, {1, 0}, make_arc({3, 0}, 1, -1, 1)), 4, 1e-15);  // only the far side
}
