#include "compatibility/compatibility_catalog.h"
#include "config/game_catalog.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <windows.h>

namespace {

using defgame::compatibility::CompatibilityProfile;
using defgame::config::ConfiguredGame;

struct MatrixOptions {
  std::filesystem::path games_config;
  std::filesystem::path compatibility_config;
  std::filesystem::path report_dir;
  std::filesystem::path output;
};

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

std::filesystem::path default_games_config_path() {
  const auto exe_dir = module_directory();
  const auto candidate = exe_dir.parent_path().parent_path() / "config" / "games.ini";
  if (std::filesystem::exists(candidate)) {
    return candidate;
  }
  return std::filesystem::current_path() / "config" / "games.ini";
}

std::filesystem::path default_compatibility_config_path() {
  const auto exe_dir = module_directory();
  const auto candidate = exe_dir.parent_path().parent_path() / "config" / "compatibility_profiles.ini";
  if (std::filesystem::exists(candidate)) {
    return candidate;
  }
  return std::filesystem::current_path() / "config" / "compatibility_profiles.ini";
}

std::filesystem::path default_output_path() {
  const auto exe_dir = module_directory();
  const auto candidate = exe_dir.parent_path().parent_path() / "docs" / "COMPATIBILITY.md";
  if (candidate.has_parent_path()) {
    return candidate;
  }
  return std::filesystem::current_path() / "docs" / "COMPATIBILITY.md";
}

void print_usage() {
  std::wcerr << L"Usage: defgame_support_matrix --games-config <path> --compat-config <path> "
                L"--output <path> [--report-dir <path>]\n";
}

std::optional<MatrixOptions> parse_args(int argc, wchar_t** argv) {
  MatrixOptions options;
  options.games_config = default_games_config_path();
  options.compatibility_config = default_compatibility_config_path();
  options.output = default_output_path();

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

    if (arg == L"--games-config") {
      const auto value = require_value(L"--games-config");
      if (!value) {
        return std::nullopt;
      }
      options.games_config = std::filesystem::path(*value);
    } else if (arg == L"--compat-config") {
      const auto value = require_value(L"--compat-config");
      if (!value) {
        return std::nullopt;
      }
      options.compatibility_config = std::filesystem::path(*value);
    } else if (arg == L"--report-dir") {
      const auto value = require_value(L"--report-dir");
      if (!value) {
        return std::nullopt;
      }
      options.report_dir = std::filesystem::path(*value);
    } else if (arg == L"--output") {
      const auto value = require_value(L"--output");
      if (!value) {
        return std::nullopt;
      }
      options.output = std::filesystem::path(*value);
    } else {
      std::wcerr << L"Unknown argument: " << arg << L'\n';
      return std::nullopt;
    }
  }

  return options;
}

std::string read_file(const std::filesystem::path& path) {
  std::ifstream stream(path);
  if (!stream.is_open()) {
    return {};
  }
  return std::string((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
}

std::string extract_json_string(const std::string& json, const std::string& key) {
  const auto key_pos = json.find("\"" + key + "\"");
  if (key_pos == std::string::npos) {
    return {};
  }
  const auto colon_pos = json.find(':', key_pos);
  if (colon_pos == std::string::npos) {
    return {};
  }
  const auto first_quote = json.find('"', colon_pos + 1);
  if (first_quote == std::string::npos) {
    return {};
  }
  const auto second_quote = json.find('"', first_quote + 1);
  if (second_quote == std::string::npos) {
    return {};
  }
  return json.substr(first_quote + 1, second_quote - first_quote - 1);
}

std::string current_status_for(
  const std::filesystem::path& report_dir,
  std::wstring_view game_id,
  std::wstring_view support_tier) {
  if (!report_dir.empty() && std::filesystem::exists(report_dir)) {
    for (const auto& entry : std::filesystem::directory_iterator(report_dir)) {
      if (!entry.is_regular_file() || entry.path().extension() != ".json") {
        continue;
      }

      const auto json = read_file(entry.path());
      if (extract_json_string(json, "game_id") != to_utf8(game_id)) {
        continue;
      }

      const auto failure_reason = extract_json_string(json, "failure_reason");
      const auto backend_kind = extract_json_string(json, "backend_kind");
      const auto runtime_fallback_reason = extract_json_string(json, "runtime_fallback_reason");
      if (json.find("\"session_started\": true") != std::string::npos && failure_reason.empty()) {
        if (backend_kind == "bypass" && !runtime_fallback_reason.empty()) {
          return "validated locally (fallback: " + runtime_fallback_reason + ")";
        }
        return "validated locally";
      }
      if (!failure_reason.empty()) {
        return "last probe failed: " + failure_reason;
      }
      return "probe recorded";
    }
  }

  if (support_tier == L"diagnostic-only" || support_tier == L"deferred-rtx") {
    return "RTX validation pending";
  }
  return "manual validation pending";
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  const auto options = parse_args(argc, argv);
  if (!options) {
    print_usage();
    return EXIT_FAILURE;
  }

  const auto games = defgame::config::LoadGameCatalog(options->games_config.wstring());
  const auto profiles = defgame::compatibility::LoadCompatibilityProfiles(options->compatibility_config.wstring());

  if (options->output.has_parent_path()) {
    std::filesystem::create_directories(options->output.parent_path());
  }

  std::ofstream stream(options->output, std::ios::trunc);
  if (!stream.is_open()) {
    std::wcerr << L"Failed to open output: " << options->output << L'\n';
    return EXIT_FAILURE;
  }

  stream << "# DefGame Compatibility Matrix\n\n";
  stream << "Generated from enabled entries in `config/games.ini` and matching profiles in `config/compatibility_profiles.ini`.\n\n";
  stream << "| Game | Support Tier | Validation Lane | Preferred Pipeline | Preferred Profile | Wrapper Hint | Current Status |\n";
  stream << "|------|--------------|-----------------|--------------------|-------------------|--------------|----------------|\n";

  for (const auto& game : games) {
    const CompatibilityProfile* profile =
      defgame::compatibility::FindCompatibilityProfileByGameId(profiles, game.id);
    const std::wstring support_tier = profile != nullptr ? profile->support_tier : L"unknown";
    const std::wstring validation_lane = profile != nullptr ? profile->validation_lane : L"unknown";
    const std::wstring preferred_pipeline = profile != nullptr && !profile->preferred_pipeline_mode.empty()
                                             ? profile->preferred_pipeline_mode
                                             : L"baseline";
    const std::wstring preferred_profile = profile != nullptr && !profile->preferred_profile_tier.empty()
                                            ? profile->preferred_profile_tier
                                            : game.default_profile;
    const std::wstring wrapper_hint = profile != nullptr ? profile->wrapper_hint : L"none";

    stream << "| " << to_utf8(game.display_name)
           << " | " << to_utf8(support_tier)
           << " | " << to_utf8(validation_lane)
           << " | " << to_utf8(preferred_pipeline)
           << " | " << to_utf8(preferred_profile)
           << " | " << to_utf8(wrapper_hint)
           << " | " << current_status_for(options->report_dir, game.id, support_tier)
           << " |\n";
  }

  stream << "\n## Notes\n\n";
  stream << "- `diagnostic-only` means the title can be probed or launched on the current machine, but it is not yet claimed as a fully supported gameplay target.\n";
  stream << "- `RTX validation pending` means final acceptance is intentionally deferred to the future `4080M` machine.\n";
  stream << "- Current `Ultra9` `Heroes IV` validation resolves to the `NPU`-first `OpenVINO GenAI` image2image pipeline contract; if the local exported pipeline directory is missing or the device path is unavailable, the runtime falls back explicitly instead of pretending the old diagnostic filter is AI enhancement.\n";
  stream << "- Wrapper hints are guidance, not hard requirements; they should be applied only when local validation shows native launch or present problems.\n";
  return EXIT_SUCCESS;
}
