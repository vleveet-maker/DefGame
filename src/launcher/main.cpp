#include "config/game_catalog.h"
#include "gpu/adapter_catalog.h"
#include "launcher/launcher_window.h"

#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace {

struct LauncherOptions {
  std::filesystem::path catalog_file;
  std::filesystem::path smoke_dump_state;
};

std::filesystem::path module_directory() {
  std::wstring buffer(MAX_PATH, L'\0');
  const DWORD written = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  buffer.resize(written);
  return std::filesystem::path(buffer).parent_path();
}

std::filesystem::path default_catalog_path() {
  const auto exe_dir = module_directory();
  const auto candidate = exe_dir.parent_path().parent_path() / "config" / "games.ini";
  if (std::filesystem::exists(candidate)) {
    return candidate;
  }
  return std::filesystem::current_path() / "config" / "games.ini";
}

std::string to_utf8(const std::wstring& value) {
  if (value.empty()) {
    return {};
  }

  const int required = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, nullptr, 0, nullptr, nullptr);
  if (required <= 1) {
    return {};
  }

  std::string output(required - 1, '\0');
  WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, output.data(), required, nullptr, nullptr);
  return output;
}

std::string escape_json(const std::string& value) {
  std::string escaped;
  escaped.reserve(value.size());
  for (const char character : value) {
    switch (character) {
      case '\\':
        escaped += "\\\\";
        break;
      case '"':
        escaped += "\\\"";
        break;
      case '\n':
        escaped += "\\n";
        break;
      case '\r':
        escaped += "\\r";
        break;
      case '\t':
        escaped += "\\t";
        break;
      default:
        escaped += character;
        break;
    }
  }
  return escaped;
}

bool write_smoke_dump(
  const std::filesystem::path& output_path,
  const defgame::launcher::LauncherStateSnapshot& state) {
  if (output_path.has_parent_path()) {
    std::filesystem::create_directories(output_path.parent_path());
  }

  std::ofstream stream(output_path, std::ios::trunc);
  if (!stream.is_open()) {
    return false;
  }

  stream << "{\n"
         << "  \"game_count\": " << state.game_count << ",\n"
         << "  \"adapter_count\": " << state.adapter_count << ",\n"
         << "  \"selected_game_id\": \"" << escape_json(to_utf8(state.selected_game_id)) << "\",\n"
         << "  \"selected_quality_tier\": \"" << escape_json(to_utf8(state.selected_quality_tier)) << "\",\n"
         << "  \"prompt_allows_free_text\": " << (state.prompt_allows_free_text ? "true" : "false") << ",\n"
         << "  \"start_enabled\": " << (state.start_enabled ? "true" : "false") << "\n"
         << "}\n";
  return true;
}

void print_usage() {
  std::wcerr << L"Usage: defgame_launcher [--catalog-file <path>] [--smoke-dump-state <path>]\n";
}

std::optional<LauncherOptions> parse_args(int argc, wchar_t** argv) {
  LauncherOptions options;
  options.catalog_file = default_catalog_path();

  for (int index = 1; index < argc; ++index) {
    const std::wstring_view arg(argv[index]);

    auto require_value = [&](const wchar_t* flag) -> std::optional<std::wstring_view> {
      if (index + 1 >= argc) {
        std::wcerr << L"Missing value for " << flag << L'\n';
        return std::nullopt;
      }
      ++index;
      return std::wstring_view(argv[index]);
    };

    if (arg == L"--catalog-file") {
      const auto value = require_value(L"--catalog-file");
      if (!value) {
        return std::nullopt;
      }
      options.catalog_file = std::filesystem::path(*value);
    } else if (arg == L"--smoke-dump-state") {
      const auto value = require_value(L"--smoke-dump-state");
      if (!value) {
        return std::nullopt;
      }
      options.smoke_dump_state = std::filesystem::path(*value);
    } else {
      std::wcerr << L"Unknown argument: " << arg << L'\n';
      return std::nullopt;
    }
  }

  return options;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  auto options = parse_args(argc, argv);
  if (!options) {
    print_usage();
    return EXIT_FAILURE;
  }

  auto games = defgame::config::LoadGameCatalog(options->catalog_file.wstring());
  auto adapters = defgame::gpu::LoadGpuAdapterEntries();

  defgame::launcher::LauncherWindow window(std::move(games), std::move(adapters));
  if (!window.initialize(GetModuleHandleW(nullptr), options->smoke_dump_state.empty())) {
    std::wcerr << L"Failed to initialize launcher window.\n";
    return EXIT_FAILURE;
  }

  if (!options->smoke_dump_state.empty()) {
    if (!write_smoke_dump(options->smoke_dump_state, window.snapshot())) {
      std::wcerr << L"Failed to write smoke dump.\n";
      return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
  }

  return window.run();
}
