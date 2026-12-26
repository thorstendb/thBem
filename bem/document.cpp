#include "bem/document.hpp"

#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <set>

#include "core/error.hpp"

namespace thbem {
namespace {

std::string number(double value) {
  char text[40];
  std::snprintf(text, sizeof text, "%.12g", value == 0 ? 0.0 : value);  // never -0
  return text;
}

class Reader {
 public:
  explicit Reader(std::string_view text) { split(text); }

  BemDocument run() {
    expect(".type:");
    if (next_text() != "hbem-domain-data") fail("The file is not of the type hbem-domain-data.");
    expect(".format:");
    if (next_text().substr(0, 2) != "1.") fail("Only format 1 can be read.");
    if (peek() == ".name:") skip(), document_.name = peek_is_section() ? "" : next_text();
    if (peek() == ".created:") skip(), document_.created = peek_is_section() ? "" : next_text();
    expect(".points:");
    while (!peek_is_section()) read_point();
    while (peek() == ".segment:") read_segment();
    while (peek() == ".domain:") read_domain();
    expect(".end");
    if (document_.domains.empty()) fail("The file contains no domain.");
    return std::move(document_);
  }

 private:
  struct Line {
    std::string text;
    int number;
  };

  void split(std::string_view text) {
    int number = 0;
    while (!text.empty()) {
      const std::size_t end = text.find('\n');
      std::string_view line = text.substr(0, end);
      text = end == std::string_view::npos ? "" : text.substr(end + 1);
      ++number;
      line = line.substr(0, line.find('#'));
      const std::size_t first = line.find_first_not_of(" \t\r");
      if (first == std::string_view::npos) continue;
      lines_.push_back({std::string(line.substr(first, line.find_last_not_of(" \t\r") - first + 1)), number});
    }
  }

  int line_number() const { return lines_.empty() ? 1 : lines_[std::min(position_, lines_.size() - 1)].number; }

  [[noreturn]] void fail(const std::string& message) const { throw Error("invalid_file", "Line " + std::to_string(line_number()) + ": " + message); }

  const std::string& peek() const {
    static const std::string nothing;
    return position_ < lines_.size() ? lines_[position_].text : nothing;
  }
  bool peek_is_section() const { return peek().empty() || peek()[0] == '.'; }
  void skip() { ++position_; }

  void expect(const std::string& section) {
    if (peek() != section) fail("Expected " + section + (peek().empty() ? ", but the file ends." : " instead of \"" + peek() + "\"."));
    skip();
  }

  std::string next_text() {
    if (peek().empty()) fail("The file ends too early.");
    return lines_[position_++].text;
  }

  /// All numbers of the next line, at least `count`.
  std::vector<double> next_numbers(std::size_t count) {
    std::vector<double> numbers;
    const std::string& text = peek();
    if (text.empty()) fail("The file ends too early.");
    const char* begin = text.c_str();
    while (*begin) {
      char* end = nullptr;
      const double value = std::strtod(begin, &end);
      if (end == begin) fail("\"" + text + "\" is not a list of numbers.");
      numbers.push_back(value);
      begin = end;
      while (*begin == ' ' || *begin == '\t' || *begin == ',') ++begin;
    }
    if (numbers.size() < count) fail("Expected " + std::to_string(count) + " numbers.");
    skip();
    return numbers;
  }

  int to_int(double value) const {
    if (value != static_cast<int>(value)) fail("Expected a whole number.");
    return static_cast<int>(value);
  }

  void read_point() {
    const std::vector<double> values = next_numbers(3);
    if (!document_.points.emplace(to_int(values[0]), Complex(values[1], values[2])).second) --position_, fail("The point exists twice.");
  }

  void read_segment() {
    expect(".segment:");
    const int id = to_int(next_numbers(1)[0]);
    BemDocument::Segment segment;
    segment.line = line_number() - 1;
    expect(".material:");
    segment.material = to_int(next_numbers(1)[0]);
    expect(".vertices:");
    while (!peek_is_section()) {
      for (double vertex : next_numbers(1)) {
        segment.vertices.push_back(to_int(vertex));
        if (!document_.points.contains(segment.vertices.back())) --position_, fail("Point " + std::to_string(segment.vertices.back()) + " does not exist.");
      }
    }
    if (segment.vertices.size() < 2) fail("A segment needs at least two points.");
    if (!document_.segments.emplace(id, segment).second) fail("Segment " + std::to_string(id) + " exists twice.");
  }

  void read_domain() {
    expect(".domain:");
    BemDocument::Domain domain;
    domain.line = line_number();
    domain.id = to_int(next_numbers(1)[0]);
    expect(".constant:");
    domain.constant = next_numbers(1)[0];
    while (peek() == ".boundary:") domain.boundaries.push_back(read_boundary());
    if (domain.boundaries.empty()) fail("The domain has no boundary.");
    document_.domains.push_back(domain);
  }

  BemDocument::Boundary read_boundary() {
    expect(".boundary:");
    BemDocument::Boundary boundary;
    boundary.line = line_number();
    next_numbers(1);  // its number has no meaning
    if (peek() == ".evaluate:") skip(), boundary.plugin = next_text();
    expect(".segments:");
    while (!peek_is_section()) {
      for (double segment : next_numbers(1)) {
        boundary.segments.push_back(to_int(segment));
        if (!document_.segments.contains(std::abs(boundary.segments.back()))) --position_, fail("Segment " + std::to_string(std::abs(boundary.segments.back())) + " does not exist.");
      }
    }
    if (peek() == ".materials:") {
      skip();
      while (!peek_is_section()) {
        const std::vector<double> values = next_numbers(4);
        boundary.materials[to_int(values[0])] = {values[1], values[2], values[3]};
      }
    }
    return boundary;
  }

  std::vector<Line> lines_;
  std::size_t position_ = 0;
  BemDocument document_;
};

}  // namespace

std::string write_document(const BemDocument& document) {
  std::string text = ".type:\nhbem-domain-data\n.format:\n1.0\n.name:\n" + document.name + "\n.created:\n" + document.created + "\n.points:\n";
  const auto line = [&](const std::string& content) { text += content + "\n"; };
  const auto list = [&](const std::vector<int>& numbers) {
    for (std::size_t i = 0; i < numbers.size(); ++i) text += (i ? " " : "") + std::to_string(numbers[i]);
    text += "\n";
  };
  for (const auto& [id, P] : document.points) line(std::to_string(id) + "  " + number(P.real()) + "  " + number(P.imag()));
  for (const auto& [id, segment] : document.segments) {
    line(".segment:\n" + std::to_string(id) + "\n.material:\n" + std::to_string(segment.material) + "\n.vertices:");
    list(segment.vertices);
  }
  for (const BemDocument::Domain& domain : document.domains) {
    line(".domain:\n" + std::to_string(domain.id) + "\n.constant:\n" + number(domain.constant));
    int id = 0;
    for (const BemDocument::Boundary& boundary : domain.boundaries) {
      line(".boundary:\n" + std::to_string(++id) + "\n.segments:");
      list(boundary.segments);
      if (boundary.materials.empty()) continue;
      line(".materials:");
      for (const auto& [material, c] : boundary.materials) line(std::to_string(material) + " " + number(c.c0) + " " + number(c.c1) + " " + number(c.cr));
    }
  }
  return text + ".end\n";
}

BemDocument read_document(std::string_view text) { return Reader(text).run(); }

}  // namespace thbem
