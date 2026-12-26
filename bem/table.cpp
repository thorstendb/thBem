#include "bem/table.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

#include "core/parallel.hpp"

namespace thbem {

std::string voltage_table(const Simulation& simulation, const Trough& trough, const std::string& name) {
  const Bounds size = bounds(trough);
  const double width = size.longer_side() / 100;  // of the grid
  const auto count = [&](double length) { return 2 + static_cast<int>(length / width + 1e-9); };
  const int columns = count(size.width), rows = count(size.height);
  const Complex corner = size.center - Complex(size.width, size.height) / 2.0;

  std::vector<std::string> lines(static_cast<std::size_t>(columns) * rows);
  parallel_for(static_cast<int>(lines.size()), 32, [&](int i) {
    const Complex P = corner + Complex(i / rows * size.width / (columns - 1), i % rows * size.height / (rows - 1));
    const double voltage = simulation.is_in_electrode(P) ? NAN : simulation.voltage_at(P);
    char text[100];
    if (std::isfinite(voltage)) std::snprintf(text, sizeof text, "%+12.8f  %+12.8f   %+.12e\n", P.real(), P.imag(), voltage);
    else std::snprintf(text, sizeof text, "%+12.8f  %+12.8f   nan\n", P.real(), P.imag());
    lines[i] = text;
  });

  std::string table = "#.type:\n# hbem-area-data\n#.format:\n# 1.0\n#.name:\n# " + name + "\n#\n";
  for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
    table += lines[i];
    if (i % rows == rows - 1) table += "\n";
  }
  return table + "#.end\n";
}

}  // namespace thbem
