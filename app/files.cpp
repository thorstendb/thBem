#include "app/files.hpp"

#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "bem/export.hpp"
#include "bem/import.hpp"
#include "bem/table.hpp"

namespace thbem {
namespace {

std::string ending(const std::string& file_name) { return std::filesystem::path(file_name).extension().string(); }

std::string title(const std::string& file_name) { return std::filesystem::path(file_name).stem().string(); }

/// Binary, so that Windows does not change the line endings.
std::string read(const std::string& file_name) {
  std::ifstream file(file_name, std::ios::binary);
  if (!file) throw Error("file", "Cannot read the file " + file_name + ".");
  return {std::istreambuf_iterator<char>(file), {}};
}

void write(const std::string& file_name, const std::string& text) {
  std::ofstream file(file_name, std::ios::binary);
  file << text;
  file.close();
  if (!file) throw Error("file", "Cannot write the file " + file_name + ".");
}

const Model& trough_only(const AnyModel& model, const char* what) {
  if (const Model* trough = std::get_if<Model>(&model)) return *trough;
  throw Error("file", std::string(what) + " files are only possible for a trough, not for a magnetic field.");
}

}  // namespace

AnyModel load_model(const std::string& file_name) {
  if (ending(file_name) == ".json") return model_from_json(read(file_name));
  if (ending(file_name) == ".bem") return import_document(read_document(read(file_name)));
  throw Error("file", "The input file must end with .json or .bem.");
}

void write_result(const AnyModel& model, const std::string& file_name) {
  if (ending(file_name) == ".json") {
    write(file_name, solve_to_json(model));
  } else if (ending(file_name) == ".dat") {
    const Model& trough = trough_only(model, ".dat");
    write(file_name, voltage_table(Simulation(trough), trough.trough, title(file_name)));
  } else {
    throw Error("file", "The output file must end with .json or .dat.");
  }
}

void export_bem(const AnyModel& model, const std::string& file_name) {
  if (ending(file_name) != ".bem") throw Error("file", "The exported file must end with .bem.");
  write(file_name, bem_text(trough_only(model, ".bem"), title(file_name)));
}

std::string bem_text(const Model& model, const std::string& name) {
  validate(model);
  const std::time_t now = std::time(nullptr);
  char created[40];
  std::strftime(created, sizeof created, "%m/%d/%y -- %H:%M:%S", std::localtime(&now));
  return write_document(export_document(model, name, created));
}

}  // namespace thbem
