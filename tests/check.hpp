// A minimal test framework: TEST defines a test, CHECK… report the values of a failed check and go on.
#pragma once

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/error.hpp"

namespace thbem::test {

struct Test {
  const char* name;
  void (*run)();
};

inline std::vector<Test>& tests() {
  static std::vector<Test> all;
  return all;
}

inline int failures = 0;
inline int failures_before_test = 0;

inline bool add(const char* name, void (*run)()) {
  tests().push_back({name, run});
  return true;
}

inline void fail(const char* file, int line, const std::string& text) {
  const int shown = ++failures - failures_before_test;
  if (shown <= 5) std::printf("  %s:%d: %s\n", file, line, text.c_str());
  if (shown == 6) std::printf("  … more\n");
}

inline void check_near(const char* file, int line, const char* expression, double actual, double expected, double tolerance) {
  if (std::abs(actual - expected) <= tolerance) return;  // also fails for nan
  char text[400];
  std::snprintf(text, sizeof text, "%s = %.12g, expected %.12g, difference %.2g > %.2g", expression, actual, expected,
                std::abs(actual - expected), tolerance);
  fail(file, line, text);
}

template <class F>
void check_error(const char* file, int line, const char* code, F run) {
  try {
    run();
    fail(file, line, std::string("expected error \"") + code + "\", but there was none");
  } catch (const Error& error) {
    if (error.code != code) fail(file, line, std::string("expected error \"") + code + "\", got \"" + error.code + "\": " + error.what());
  }
}

}  // namespace thbem::test

#define TEST(name)                                                                \
  static void name();                                                             \
  static const bool name##_added = thbem::test::add(#name, name);                 \
  static void name()

#define CHECK(condition)                                                          \
  do {                                                                            \
    if (!(condition)) thbem::test::fail(__FILE__, __LINE__, #condition " is false"); \
  } while (false)

#define CHECK_NEAR(actual, expected, tolerance) \
  thbem::test::check_near(__FILE__, __LINE__, #actual, (actual), (expected), (tolerance))

#define CHECK_ERROR(code, ...) thbem::test::check_error(__FILE__, __LINE__, code, [&] { __VA_ARGS__; })

int main() {
  for (const auto& test : thbem::test::tests()) {
    const int before = thbem::test::failures_before_test = thbem::test::failures;
    try {
      test.run();
    } catch (const std::exception& error) {
      thbem::test::fail(test.name, 0, std::string("unexpected exception: ") + error.what());
    }
    std::printf("%-6s %s\n", thbem::test::failures == before ? "ok" : "FAILED", test.name);
  }
  return thbem::test::failures == 0 ? 0 : 1;
}
