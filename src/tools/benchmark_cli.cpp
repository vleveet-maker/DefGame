#include "runtime/runtime_app.h"

#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace {

using defgame::runtime::RuntimeConfig;

constexpr std::string_view kBenchmarkJsonKeys[] = {
  "fps_avg",
  "fps_min",
  "frame_ms_p95",
  "latency_ms_avg",
  "backend",
  "source",
  "frame_count",
};

void print_usage() {
  std::cerr << "Usage: defgame_benchmark --source test-window|desktop --backend auto|wgc|dxgi "
               "--frames <int> --warmup-frames <int> --report-json <path>\n";
}

std::optional<RuntimeConfig> parse_args(int argc, char** argv) {
  RuntimeConfig config;
  config.benchmark_mode = true;
  config.metrics_overlay_enabled = false;
  config.duration_ms = 60000;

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
    } else if (arg == "--frames") {
      auto value = require_value("--frames");
      if (!value) {
        return std::nullopt;
      }
      config.frame_limit = static_cast<std::uint32_t>(std::stoul(std::string{*value}));
    } else if (arg == "--warmup-frames") {
      auto value = require_value("--warmup-frames");
      if (!value) {
        return std::nullopt;
      }
      config.warmup_frames = static_cast<std::uint32_t>(std::stoul(std::string{*value}));
    } else if (arg == "--report-json") {
      auto value = require_value("--report-json");
      if (!value) {
        return std::nullopt;
      }
      config.report_json_path = std::string{*value};
    } else {
      std::cerr << "Unknown argument: " << arg << '\n';
      return std::nullopt;
    }
  }

  if (config.frame_limit == 0 || config.report_json_path.empty()) {
    return std::nullopt;
  }

  (void)kBenchmarkJsonKeys;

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
