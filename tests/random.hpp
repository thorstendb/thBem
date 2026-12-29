// Random numbers that are the same with every compiler. The distributions of the standard library are not.
#pragma once

#include <random>

#include "core/numbers.hpp"

namespace thbem::test {

class Random {
 public:
  explicit Random(unsigned seed) : numbers_(seed) {}
  double number(double low, double high) { return low + (high - low) * (numbers_() / 4294967296.0); }
  Complex point(double size) {
    const double x = number(-size, size), y = number(-size, size);
    return {x, y};
  }

 private:
  std::mt19937 numbers_;
};

}  // namespace thbem::test
