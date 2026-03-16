#include "runtime/runtime_app.h"

#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace {

using defgame::runtime::RuntimeConfig;

void print_usage() {
  std::cerr << "Usage: defgame_app --source test-window|desktop --backend auto|wgc|dxgi "
               "--duration-ms <int> [--metrics-overlay on|off]\n";
}

std::optional<RuntimeConfig> parse_args(int argc, char** argv) {
  RuntimeConfig config;
#if defined(_DEBUG)
  config.metrics_overlay_enabled = true;
#endif

  for (int i = 1; i < argc; ++i) {
    const std::string_view arg{argv[i]};

    auto require_value = [&](const char* flag) -> std::optional<std::string_view> {
      if (i + 1 >= argc) {
        std::cerr << "Missing value for " << flag << '\n';
        return std::nullopt;
      }
      ++i;
      return std::string_view{argv[i]};
    };

    if (arg == "--source") {
      auto value = require_value("--source");
      if (!value) {
        return std::nullopt;
      }
      config.source = std::string{*value};
    } else if (arg == "--backend") {
      auto value = require_value("--backend");
      if (!value) {
        return std::nullopt;
      }
      config.backend = std::string{*value};
    } else if (arg == "--duration-ms") {
      auto value = require_value("--duration-ms");
      if (!value) {
        return std::nullopt;
      }
      config.duration_ms = std::stoi(std::string{*value});
    } else if (arg == "--metrics-overlay") {
      auto value = require_value("--metrics-overlay");
      if (!value) {
        return std::nullopt;
      }
      config.metrics_overlay_enabled = *value == "on";
    } else {
      std::cerr << "Unknown argument: " << arg << '\n';
      return std::nullopt;
    }
  }

  return config;
}

}  // namespace

int main(int argc, char** argv) {
  auto parsed = parse_args(argc, argv);
  if (!parsed) {
    print_usage();
    return EXIT_FAILURE;
  }

  defgame::runtime::RuntimeApp app{std::move(*parsed)};
  return app.run();
}
