// Basic number types. Points of the plane are complex numbers, P = x + iy, as in the specification.
#pragma once

#include <complex>
#include <numbers>

namespace thbem {

using Complex = std::complex<double>;

inline constexpr double pi = std::numbers::pi;
inline constexpr double ln2 = std::numbers::ln2;

/// Component of `a` in the direction of `b`, times |b|.
inline double dot(Complex a, Complex b) { return a.real() * b.real() + a.imag() * b.imag(); }

/// Positive if `b` points to the left of `a`.
inline double cross(Complex a, Complex b) { return a.real() * b.imag() - a.imag() * b.real(); }

}  // namespace thbem
