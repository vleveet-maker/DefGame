#include "runtime/runtime_app.h"

#include <cstdlib>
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

void print_usage() {
  std::wcerr << L"Usage: defgame_app --source test-window|desktop --backend auto|wgc|dxgi "
                L"--duration-ms <int> [--metrics-overlay on|off] [--session-file <path>] "
                L"[--game-id <id>] [--profile-tier <tier>] [--style-prompt <text>]\n";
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
    } else {
      std::wcerr << L"Unknown argument: " << arg << L'\n';
      return std::nullopt;
    }
  }

  return config;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  auto parsed = parse_args(argc, argv);
  if (!parsed) {
    print_usage();
    return EXIT_FAILURE;
  }

  defgame::runtime::RuntimeApp app{std::move(*parsed)};
  return app.run();
}
