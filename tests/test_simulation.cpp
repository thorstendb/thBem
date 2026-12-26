#include "core/simulation.hpp"
#include "tests/check.hpp"
#include "tests/models.hpp"

using namespace thbem;
using namespace thbem::test;

TEST(result_of_the_start_model) {
  const Simulation simulation(start_model());
  const Result result = simulation.result();
  CHECK(result.equipotentials.size() == 19 && result.field_lines.size() == 20 && result.electrodes.size() == 4);
  CHECK_NEAR(result.electrodes[3].voltage, 15, 1e-9);
  CHECK_NEAR(result.electrodes[0].current, 50, 1e-7);  // 30 V · 10 / 6
  CHECK_NEAR(result.equipotentials[9].path[0].imag(), 0, 1e-7);  // 15 V, in lengths of the model
  CHECK_NEAR(simulation.voltage_at({4.9, -2}), 25, 1e-9);
  CHECK(std::isnan(simulation.voltage_at({5.1, 0})));
}

TEST(voltages_refer_to_the_reference_electrode) {
  Model model = start_model();
  model.reference = "probe";
  model.display = {5, 10};
  const Simulation simulation(model);
  const Result result = simulation.result();
  CHECK_NEAR(result.electrodes[0].voltage, 15, 1e-9);
  CHECK_NEAR(result.electrodes[1].voltage, -15, 1e-9);
  CHECK_NEAR(simulation.voltage_at({0, 1}), -5, 1e-9);
  CHECK(result.equipotentials.size() == 5 && result.field_lines.size() == 10);  // -10, -5, 0, 5, 10
  CHECK_NEAR(result.equipotentials[2].voltage, 0, 1e-12);
  CHECK_NEAR(result.equipotentials[2].path[0].imag(), 0, 1e-6);
}

TEST(no_lines_if_all_voltages_are_equal) {
  Model model = start_model();
  model.electrodes[1].voltage = 30;
  const Result result = Simulation(model).result();
  CHECK(result.equipotentials.empty() && result.field_lines.empty());
  CHECK_NEAR(result.electrodes[3].voltage, 0, 1e-9);  // relative to the upper electrode
}

TEST(probes) {
  Model model = start_model();
  model.obstacles = {{"conducting", CircleShape{{-2, 0}, 1}, 8}, {"insulating", CircleShape{{2, 0}, 1}, 0}};
  model.electrodes.push_back(measure("in conducting", Shape(PointShape{{-2, 0}})));
  model.electrodes.push_back(measure("in insulating", Shape(PointShape{{2, 0}})));
  model.electrodes.push_back(measure("on electrode", Shape(PointShape{{1, -3}})));
  model.electrodes.push_back(measure("on wall", Shape(PointShape{{5, 1}})));
  const std::vector<ElectrodeResult> results = Simulation(model).result().electrodes;
  CHECK_NEAR(results[4].voltage, 15, 0.2);
  CHECK(std::isnan(results[5].voltage));
  CHECK_NEAR(results[6].voltage, 30, 0);
  CHECK(results[7].voltage > 8 && results[7].voltage < 12);
}

TEST(currents_add_up_to_zero_and_the_accuracy_is_shown) {
  for (const Example& example : examples()) {
    const Result result = Simulation(example.model).result();
    CHECK_NEAR(relative_current_sum(result.electrodes), 0, 1e-6);
    CHECK(result.accuracy.mean < 1e-5 && result.accuracy.max < 1e-3 && result.accuracy.mean <= result.accuracy.max);
  }
}

TEST(invalid_models_are_rejected) {
  Model model = start_model();
  model.electrodes.clear();
  model.reference.reset();
  CHECK_ERROR("no_supply", Simulation{model});
}

// Obstacles between the extremes: almost insulating and almost metal
TEST(extreme_conductivities) {
  const auto voltage = [](double conductivity) {
    Model model = start_model();
    model.obstacles = {{"s", RectangleShape{{1, 0.5}, 2, 1, 30}, conductivity}};
    return Simulation(model).voltage_at({-0.5, 0.5});
  };
  CHECK_NEAR(voltage(1e-9), voltage(0), 1e-5);
  CHECK_NEAR(voltage(1), 12.5, 1e-6);
  Model metal = start_model();
  metal.electrodes.push_back(measure("m", Shape(RectangleShape{{1, 0.5}, 2, 1, 30})));
  CHECK_NEAR(voltage(1e9), Simulation(metal).voltage_at({-0.5, 0.5}), 1e-4);
}

TEST(results_do_not_depend_on_the_order_of_threads) {
  const Model model = examples()[8].model;
  const Result first = Simulation(model).result(), second = Simulation(model).result();
  CHECK(first.equipotentials.size() == second.equipotentials.size());
  for (std::size_t i = 0; i < first.equipotentials.size(); ++i) CHECK(first.equipotentials[i].path == second.equipotentials[i].path);
  CHECK(first.field_lines == second.field_lines);
}
