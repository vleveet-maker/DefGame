#include "runtime/runtime_app.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

#include <windows.h>

namespace {

using defgame::runtime::RuntimeConfig;

std::string to_utf8(std::wstring_view value) {
  if (value.empty()) {
    return {};
  }

  const int required = WideCharToMultiByte(
    CP_UTF8,
    0,
    value.data(),
    static_cast<int>(value.size()),
    nullptr,
    0,
    nullptr,
    nullptr);
  if (required <= 0) {
    return {};
  }

  std::string output(static_cast<std::size_t>(required), '\0');
  WideCharToMultiByte(
    CP_UTF8,
    0,
    value.data(),
    static_cast<int>(value.size()),
    output.data(),
    required,
    nullptr,
    nullptr);
  return output;
}

std::filesystem::path module_directory() {
  std::wstring buffer(MAX_PATH, L'\0');
  const DWORD written = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  buffer.resize(written);
  return std::filesystem::path(buffer).parent_path();
}

std::filesystem::path find_project_config_path(std::wstring_view filename) {
  auto current = module_directory();
  while (!current.empty()) {
    const auto candidate = current / "config" / std::wstring(filename);
    if (std::filesystem::exists(candidate)) {
      return candidate;
    }

    const auto parent = current.parent_path();
    if (parent == current) {
      break;
    }
    current = parent;
  }

  return std::filesystem::current_path() / "config" / std::wstring(filename);
}

std::filesystem::path default_inference_config_path() {
  return find_project_config_path(L"inference_profiles.ini");
}

std::filesystem::path default_accelerator_config_path() {
  return find_project_config_path(L"accelerator_backends.ini");
}

void enable_dpi_awareness() {
  (void)SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
}

void print_usage() {
  std::wcerr << L"Usage: defgame_app --source test-window|desktop|game-window --backend auto|wgc|dxgi "
                L"--duration-ms <int> [--metrics-overlay on|off] [--session-file <path>] "
                L"[--game-id <id>] [--profile-tier <tier>] [--style-prompt <text>] "
                L"[--pipeline baseline|ai|bypass] [--provider auto|openvino|directml|tensorrt|cpu|bypass] "
                L"[--present-mode processed|compare-vertical] "
                L"[--capture-target-pid <pid>] "
                L"[--execution-lane <lane>] [--game-pace <pace>] [--override-mode <mode>] "
                L"[--adaptive-reason <text>] [--adaptive-source <text>] "
                L"[--allow-runtime-downgrade on|off] [--target-min-fps <value>] "
                L"[--max-latency-ms <value>] "
                L"[--inference-config <path>] [--accelerator-config <path>]\n";
}

std::optional<RuntimeConfig> parse_args(int argc, wchar_t** argv) {
  RuntimeConfig config;
#if defined(_DEBUG)
  config.metrics_overlay_enabled = true;
#endif

  for (int i = 1; i < argc; ++i) {
    const std::wstring_view arg{argv[i]};

    auto require_value = [&](const wchar_t* flag) -> std::optional<std::wstring_view> {
      if (i + 1 >= argc) {
        std::wcerr << L"Missing value for " << flag << L'\n';
        return std::nullopt;
      }
      ++i;
      return std::wstring_view{argv[i]};
    };

    if (arg == L"--source") {
      auto value = require_value(L"--source");
      if (!value) {
        return std::nullopt;
      }
      config.source = to_utf8(*value);
    } else if (arg == L"--backend") {
      auto value = require_value(L"--backend");
      if (!value) {
        return std::nullopt;
      }
      config.backend = to_utf8(*value);
    } else if (arg == L"--duration-ms") {
      auto value = require_value(L"--duration-ms");
      if (!value) {
        return std::nullopt;
      }
      config.duration_ms = std::stoi(std::wstring{*value});
    } else if (arg == L"--metrics-overlay") {
      auto value = require_value(L"--metrics-overlay");
      if (!value) {
        return std::nullopt;
      }
      config.metrics_overlay_enabled = *value == L"on";
    } else if (arg == L"--session-file") {
      auto value = require_value(L"--session-file");
      if (!value) {
        return std::nullopt;
      }
      config.session_file_path = std::wstring(*value);
    } else if (arg == L"--game-id") {
      auto value = require_value(L"--game-id");
      if (!value) {
        return std::nullopt;
      }
      config.game_id = to_utf8(*value);
    } else if (arg == L"--profile-tier") {
      auto value = require_value(L"--profile-tier");
      if (!value) {
        return std::nullopt;
      }
      config.profile_tier = to_utf8(*value);
    } else if (arg == L"--style-prompt") {
      auto value = require_value(L"--style-prompt");
      if (!value) {
        return std::nullopt;
      }
      config.style_prompt = to_utf8(*value);
    } else if (arg == L"--execution-lane") {
      auto value = require_value(L"--execution-lane");
      if (!value) {
        return std::nullopt;
      }
      config.execution_lane = to_utf8(*value);
    } else if (arg == L"--game-pace") {
      auto value = require_value(L"--game-pace");
      if (!value) {
        return std::nullopt;
      }
      config.game_pace_class = to_utf8(*value);
    } else if (arg == L"--override-mode") {
      auto value = require_value(L"--override-mode");
      if (!value) {
        return std::nullopt;
      }
      config.override_mode = to_utf8(*value);
    } else if (arg == L"--adaptive-reason") {
      auto value = require_value(L"--adaptive-reason");
      if (!value) {
        return std::nullopt;
      }
      config.adaptive_reason = to_utf8(*value);
    } else if (arg == L"--adaptive-source") {
      auto value = require_value(L"--adaptive-source");
      if (!value) {
        return std::nullopt;
      }
      config.adaptive_source = to_utf8(*value);
    } else if (arg == L"--allow-runtime-downgrade") {
      auto value = require_value(L"--allow-runtime-downgrade");
      if (!value) {
        return std::nullopt;
      }
      config.allow_runtime_downgrade = (*value == L"on");
    } else if (arg == L"--target-min-fps") {
      auto value = require_value(L"--target-min-fps");
      if (!value) {
        return std::nullopt;
      }
      config.adaptive_target_min_fps = std::stod(std::wstring{*value});
    } else if (arg == L"--max-latency-ms") {
      auto value = require_value(L"--max-latency-ms");
      if (!value) {
        return std::nullopt;
      }
      config.adaptive_max_latency_ms = std::stod(std::wstring{*value});
    } else if (arg == L"--pipeline") {
      auto value = require_value(L"--pipeline");
      if (!value) {
        return std::nullopt;
      }
      config.pipeline_mode = to_utf8(*value);
    } else if (arg == L"--provider") {
      auto value = require_value(L"--provider");
      if (!value) {
        return std::nullopt;
      }
      config.provider = to_utf8(*value);
    } else if (arg == L"--present-mode") {
      auto value = require_value(L"--present-mode");
      if (!value) {
        return std::nullopt;
      }
      config.present_mode = to_utf8(*value);
    } else if (arg == L"--capture-target-pid") {
      auto value = require_value(L"--capture-target-pid");
      if (!value) {
        return std::nullopt;
      }
      config.capture_target_pid = static_cast<std::uint32_t>(std::stoul(std::wstring{*value}));
    } else if (arg == L"--report-json") {
      auto value = require_value(L"--report-json");
      if (!value) {
        return std::nullopt;
      }
      config.report_json_path = to_utf8(*value);
    } else if (arg == L"--inference-config") {
      auto value = require_value(L"--inference-config");
      if (!value) {
        return std::nullopt;
      }
      config.inference_config_path = std::wstring(*value);
    } else if (arg == L"--accelerator-config") {
      auto value = require_value(L"--accelerator-config");
      if (!value) {
        return std::nullopt;
      }
      config.accelerator_config_path = std::wstring(*value);
    } else {
      std::wcerr << L"Unknown argument: " << arg << L'\n';
      return std::nullopt;
    }
  }

  if (config.pipeline_mode == "ai" && config.inference_config_path.empty()) {
    config.inference_config_path = default_inference_config_path().wstring();
  }
  if (config.pipeline_mode == "ai" && config.accelerator_config_path.empty()) {
    config.accelerator_config_path = default_accelerator_config_path().wstring();
  }

  return config;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  enable_dpi_awareness();
  auto parsed = parse_args(argc, argv);
  if (!parsed) {
    print_usage();
    return EXIT_FAILURE;
  }

  defgame::runtime::RuntimeApp app{std::move(*parsed)};
  return app.run();
}
