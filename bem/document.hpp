// The contents of a `.bem` file (format hbem-domain-data 1.0): points, segments between them and domains
// with their boundaries. Reading and writing only, without any meaning.
// Section "Dateien im .bem-Format" of the specification.
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "core/numbers.hpp"

namespace thbem {

struct BemDocument {
  struct Segment {
    int material = 0;
    std::vector<int> vertices;
    int line = 0;  // in the file, for error messages
  };
  /// Condition c0 u + c1 q = cr
  struct Material {
    double c0 = 0, c1 = 0, cr = 0;
  };
  struct Boundary {
    std::vector<int> segments;  // negative: backwards
    std::map<int, Material> materials;
    std::string plugin;  // from .evaluate:, otherwise empty
    int line = 0;
  };
  struct Domain {
    int id = 0;
    double constant = 1;
    std::vector<Boundary> boundaries;
    int line = 0;
  };

  std::string name, created;
  std::map<int, Complex> points;
  std::map<int, Segment> segments;
  std::vector<Domain> domains;
};

/// Always with LF at the end of every line, because other readers accept nothing else.
std::string write_document(const BemDocument& document);

/// Throws Error "invalid_file" with the number of the line. Accepts CRLF, empty lines and comments from #.
BemDocument read_document(std::string_view text);

}  // namespace thbem
