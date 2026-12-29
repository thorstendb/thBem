#include "app/server.hpp"

#include <httplib.h>

#include <mutex>
#include <string>

#include "app/files.hpp"
#include "app/page.hpp"
#include "bem/document.hpp"
#include "bem/import.hpp"

namespace thbem {
namespace {

constexpr int bad_request = 400, forbidden = 403, unprocessable = 422;
constexpr std::size_t largest_request = 4 << 20;  // bytes

class Server {
 public:
  explicit Server(const AnyModel& model) {
    set_model(model);
    // Another program must not be able to use the port at the same time.
    server_.set_socket_options([](socket_t socket) {
#ifdef _WIN32
      httplib::set_socket_opt(socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
#else
      httplib::set_socket_opt(socket, SOL_SOCKET, SO_REUSEADDR, 1);  // only for a quick restart
#endif
    });
    server_.set_tcp_nodelay(true);  // answers must not wait, or dragging would stutter
    server_.set_payload_max_length(largest_request);
    server_.set_pre_routing_handler(check_origin);
    server_.set_exception_handler([](const httplib::Request&, httplib::Response& response, std::exception_ptr) {
      send_error(response, 500, Error("internal", "An unexpected error occurred."));
    });
    server_.Get("/", [](const httplib::Request&, httplib::Response& response) { response.set_content(std::string(page()), "text/html; charset=utf-8"); });
    server_.Get("/models", [this](const httplib::Request&, httplib::Response& response) { send_models(response); });
    server_.Get("/model.bem", [this](const httplib::Request&, httplib::Response& response) { export_model(response); });
    server_.Post("/import", [this](const httplib::Request& request, httplib::Response& response) { import_model(request, response); });
    server_.Post("/solve", [this](const httplib::Request& request, httplib::Response& response) { solve(request, response); });
  }

  void run(int port, const std::function<void(const std::string&)>& ready) {
    if (port == 0) port = server_.bind_to_any_port("127.0.0.1");
    else if (!server_.bind_to_port("127.0.0.1", port)) port = -1;
    if (port < 0) throw Error("port_in_use", "The port cannot be opened. It may be in use by another program. Choose another one with --port.");
    ready("http://127.0.0.1:" + std::to_string(port));
    server_.listen_after_bind();
  }

 private:
  static constexpr const char* json_type = "application/json";

  static void send_error(httplib::Response& response, int status, const Error& error) {
    response.status = status;
    response.set_content(error_to_json(error), json_type);
  }

  /// Only pages from this server may use it. Other web pages in the same browser are turned away, even if
  /// their name was made to point to this computer.
  static httplib::Server::HandlerResponse check_origin(const httplib::Request& request, httplib::Response& response) {
    const auto is_local = [](std::string host) {
      host = host.substr(0, host.rfind(':'));
      return host == "127.0.0.1" || host == "localhost";
    };
    const std::string origin = request.get_header_value("Origin");
    const std::string scheme = "http://";
    const bool own_origin = origin.empty() || origin == scheme + request.get_header_value("Host");
    if (is_local(request.get_header_value("Host")) && own_origin) return httplib::Server::HandlerResponse::Unhandled;
    send_error(response, forbidden, Error("forbidden", "Only pages of this program may use it."));
    return httplib::Server::HandlerResponse::Handled;
  }

  void set_model(const AnyModel& model) {
    const std::lock_guard lock(model_mutex_);
    magnets_active_ = std::holds_alternative<MagnetModel>(model);
    if (magnets_active_) magnets_ = std::get<MagnetModel>(model);
    else trough_ = std::get<Model>(model);
  }

  void send_models(httplib::Response& response) {
    const std::lock_guard lock(model_mutex_);
    response.set_content(models_to_json(trough_, magnets_, magnets_active_), json_type);
  }

  Model current_trough() {
    const std::lock_guard lock(model_mutex_);
    return trough_;
  }

  void export_model(httplib::Response& response) {
    try {
      response.set_content(bem_text(current_trough(), "thBem"), "text/plain; charset=utf-8");
      response.set_header("Content-Disposition", "attachment; filename=\"model.bem\"");
    } catch (const Error& error) {
      send_error(response, unprocessable, error);
    }
  }

  void import_model(const httplib::Request& request, httplib::Response& response) {
    try {
      const Model model = import_document(read_document(request.body));
      set_model(model);
      response.set_content(model_to_json(model), json_type);
    } catch (const Error& error) {
      send_error(response, bad_request, error);
    }
  }

  void solve(const httplib::Request& request, httplib::Response& response) {
    AnyModel model;
    try {
      model = model_from_json(request.body);
    } catch (const Error& error) {
      return send_error(response, bad_request, error);
    }
    try {
      const std::lock_guard lock(solve_mutex_);  // one after the other, each uses all processor cores
      response.set_content(solve_to_json(model), json_type);
      set_model(model);
    } catch (const Error& error) {
      send_error(response, unprocessable, error);
    }
  }

  httplib::Server server_;
  Model trough_ = start_model();
  MagnetModel magnets_ = start_magnets();
  bool magnets_active_ = false;  // the tab that was used last
  std::mutex model_mutex_, solve_mutex_;
};

}  // namespace

void serve(const AnyModel& model, int port, const std::function<void(const std::string&)>& ready) { Server(model).run(port, ready); }

}  // namespace thbem
