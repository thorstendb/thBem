#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "app/files.hpp"
#include "app/json_format.hpp"
#include "check.hpp"
#include "models.hpp"

using namespace thbem;

namespace {

struct Folder {
  std::filesystem::path path = std::filesystem::temp_directory_path() / "thbem-test-files";
  Folder() { std::filesystem::create_directories(path); }
  ~Folder() { std::filesystem::remove_all(path); }
  std::string operator/(const char* name) const { return (path / name).string(); }
};

std::string read(const std::string& file) {
  std::ifstream stream(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(stream), {}};
}

}  // namespace

TEST(export_and_import) {
  const Folder folder;
  export_bem(start_model(), folder / "start.bem");
  const std::string text = read(folder / "start.bem");
  CHECK(text.starts_with(".type:\nhbem-domain-data\n") && text.ends_with(".end\n"));
  CHECK(text.find(".name:\nstart\n") != std::string::npos);
  CHECK(text.find('\r') == std::string::npos);
  const Model model = std::get<Model>(load_model(folder / "start.bem"));
  CHECK(model.electrodes.size() == 2);
  CHECK_NEAR(Simulation(model).voltage_at(0), 15, 1e-9);
}

// The file was written by hand and read by HBem.
TEST(import_of_the_example) { CHECK_NEAR(Simulation(std::get<Model>(load_model("examples/start.bem"))).voltage_at({1, 1.5}), 7.5, 1e-9); }

TEST(results) {
  const Folder folder;
  const Model model = std::get<Model>(load_model("examples/block.json"));
  write_result(model, folder / "result.json");
  CHECK(read(folder / "result.json") == result_to_json(Simulation(model).result(), 9));
  write_result(model, folder / "table.dat");
  const std::string table = read(folder / "table.dat");
  CHECK(table.find("hbem-area-data") != std::string::npos);
  CHECK(std::count(table.begin(), table.end(), '\n') > 10000);
}

TEST(magnetic_fields) {
  const Folder folder;
  const AnyModel model = load_model("examples/magnets-start.json");
  write_result(model, folder / "result.json");
  CHECK(read(folder / "result.json") == result_to_json(MagnetSimulation(start_magnets()).result(), 20));
  CHECK_ERROR("file", write_result(model, folder / "table.dat"));
  CHECK_ERROR("file", export_bem(model, folder / "model.bem"));
  CHECK(!std::filesystem::exists(folder / "table.dat") && !std::filesystem::exists(folder / "model.bem"));
}

TEST(wrong_files) {
  const Folder folder;
  CHECK_ERROR("file", load_model(folder / "missing.json"));
  CHECK_ERROR("file", load_model("README.md"));
  CHECK_ERROR("file", write_result(start_model(), folder / "result.txt"));
  CHECK_ERROR("file", export_bem(start_model(), folder / "model.json"));
  CHECK_ERROR("file", export_bem(start_model(), folder / "no folder/model.bem"));
  Model model = start_model();
  model.electrodes[0].voltage.reset();
  CHECK_ERROR("no_voltage", export_bem(model, folder / "model.bem"));
  CHECK(!std::filesystem::exists(folder / "model.bem"));
}
