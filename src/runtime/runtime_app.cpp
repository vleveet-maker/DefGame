#include "runtime/runtime_app.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

namespace defgame::runtime {

RuntimeApp::RuntimeApp(RuntimeConfig config) : config_(std::move(config)) {}

int RuntimeApp::run() {
  if (!create_device()) {
    return EXIT_FAILURE;
  }

  if (!create_window()) {
    return EXIT_FAILURE;
  }

  if (!initialize_backend()) {
    return EXIT_FAILURE;
  }

  log("runtime_ready");
  std::this_thread::sleep_for(std::chrono::milliseconds(config_.duration_ms));
  return EXIT_SUCCESS;
}

bool RuntimeApp::create_device() {
  log("device_created");
  return true;
}

bool RuntimeApp::create_window() {
  log("window_created");
  return true;
}

bool RuntimeApp::initialize_backend() {
  log("backend_initialized=" + config_.backend);
  return true;
}

void RuntimeApp::log(const std::string& message) const {
  std::cout << message << '\n';
}

}  // namespace defgame::runtime
