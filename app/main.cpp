// The program thbem: command line and start of the web server. Section "Programmstart" of the specification.
#include <cxxopts.hpp>
#include <iostream>

#include "app/files.hpp"
#include "app/server.hpp"
#include "core/error.hpp"

int main(int argc, char** argv) {
  using namespace thbem;
  cxxopts::Options options("thbem", "Equipotential and field lines in an electrolytic trough, and field lines of magnets.\nWithout options the program shows its GUI in the browser.\n");
  options.add_options()
      ("p,port", "TCP port of the GUI", cxxopts::value<int>()->default_value("8080"), "number")
      ("i,input", "model to start with: .json or .bem", cxxopts::value<std::string>(), "file")
      ("o,output", "calculate once, write the result and exit: .json for lines and measured values, .dat for a table of voltages in a trough", cxxopts::value<std::string>(), "file")
      ("e,export", "write the trough as a .bem file and exit", cxxopts::value<std::string>(), "file")
      ("v,version", "show the version and exit")
      ("h,help", "show this help and exit");
  try {
    const cxxopts::ParseResult arguments = options.parse(argc, argv);
    if (!arguments.unmatched().empty()) throw Error("arguments", "Unexpected argument " + arguments.unmatched().front() + ". See --help.");
    if (arguments.count("help")) {
      std::cout << options.help();
      return 0;
    }
    if (arguments.count("version")) {
      std::cout << "thbem " THBEM_VERSION "\n";
      return 0;
    }
    const int port = arguments["port"].as<int>();
    if (port < 0 || port > 65535) throw Error("arguments", "The port must be a number up to 65535.");

    const AnyModel model = arguments.count("input") ? load_model(arguments["input"].as<std::string>()) : start_model();
    if (arguments.count("export")) export_bem(model, arguments["export"].as<std::string>());
    if (arguments.count("output")) write_result(model, arguments["output"].as<std::string>());
    if (arguments.count("export") || arguments.count("output")) return 0;

    serve(model, port, [](const std::string& address) { std::cout << "thBem is running at " << address << "\nPress Ctrl+C to stop." << std::endl; });
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "thbem: " << error.what() << "\n";
    return 1;
  }
}
