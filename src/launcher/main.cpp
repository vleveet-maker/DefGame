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
  std::filesystem::path adaptive_rules_file;
  std::filesystem::path compatibility_profiles_file;
  std::filesystem::path inference_profiles_file;
  std::filesystem::path accelerator_profiles_file;
  std::filesystem::path smoke_dump_state;
  std::wstring auto_start_game_id;
  int adapter_index{0};
  bool adapter_index_explicit{false};
  std::wstring override_mode{L"auto"};
  std::wstring style_prompt;
  std::filesystem::path session_report;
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

std::filesystem::path default_runtime_path() {
  return module_directory() / "defgame_app.exe";
}

std::filesystem::path default_adaptive_rules_path() {
  const auto exe_dir = module_directory();
  const auto candidate = exe_dir.parent_path().parent_path() / "config" / "adaptive_rules.ini";
  if (std::filesystem::exists(candidate)) {
    return candidate;
  }
  return std::filesystem::current_path() / "config" / "adaptive_rules.ini";
}

std::filesystem::path default_compatibility_profiles_path() {
  const auto exe_dir = module_directory();
  const auto candidate = exe_dir.parent_path().parent_path() / "config" / "compatibility_profiles.ini";
  if (std::filesystem::exists(candidate)) {
    return candidate;
  }
  return std::filesystem::current_path() / "config" / "compatibility_profiles.ini";
}

std::filesystem::path default_inference_profiles_path() {
  const auto exe_dir = module_directory();
  const auto candidate = exe_dir.parent_path().parent_path() / "config" / "inference_profiles.ini";
  if (std::filesystem::exists(candidate)) {
    return candidate;
  }
  return std::filesystem::current_path() / "config" / "inference_profiles.ini";
}

std::filesystem::path default_accelerator_profiles_path() {
  const auto exe_dir = module_directory();
  const auto candidate = exe_dir.parent_path().parent_path() / "config" / "accelerator_backends.ini";
  if (std::filesystem::exists(candidate)) {
    return candidate;
  }
  return std::filesystem::current_path() / "config" / "accelerator_backends.ini";
}

std::filesystem::path default_session_report_path() {
  return module_directory().parent_path() / "session" / "last-session-report.json";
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
         << "  \"selected_execution_lane\": \"" << escape_json(to_utf8(state.selected_execution_lane)) << "\",\n"
         << "  \"selected_pace_class\": \"" << escape_json(to_utf8(state.selected_pace_class)) << "\",\n"
         << "  \"override_mode\": \"" << escape_json(to_utf8(state.override_mode)) << "\",\n"
         << "  \"effective_pipeline_mode\": \"" << escape_json(to_utf8(state.effective_pipeline_mode)) << "\",\n"
         << "  \"effective_provider\": \"" << escape_json(to_utf8(state.effective_provider)) << "\",\n"
         << "  \"effective_profile_tier\": \"" << escape_json(to_utf8(state.effective_profile_tier)) << "\",\n"
         << "  \"effective_present_mode\": \"" << escape_json(to_utf8(state.effective_present_mode)) << "\",\n"
         << "  \"effective_backend_kind\": \"" << escape_json(to_utf8(state.effective_backend_kind)) << "\",\n"
         << "  \"effective_accelerator_device\": \"" << escape_json(to_utf8(state.effective_accelerator_device)) << "\",\n"
         << "  \"effective_artifact_kind\": \"" << escape_json(to_utf8(state.effective_artifact_kind)) << "\",\n"
         << "  \"effective_style_prompt_mode\": \"" << escape_json(to_utf8(state.effective_style_prompt_mode)) << "\",\n"
         << "  \"adaptive_reason\": \"" << escape_json(to_utf8(state.adaptive_reason)) << "\",\n"
         << "  \"selected_support_tier\": \"" << escape_json(to_utf8(state.selected_support_tier)) << "\",\n"
         << "  \"selected_validation_lane\": \"" << escape_json(to_utf8(state.selected_validation_lane)) << "\",\n"
         << "  \"selected_wrapper_hint\": \"" << escape_json(to_utf8(state.selected_wrapper_hint)) << "\",\n"
         << "  \"selected_notes_slug\": \"" << escape_json(to_utf8(state.selected_notes_slug)) << "\",\n"
         << "  \"prompt_allows_free_text\": " << (state.prompt_allows_free_text ? "true" : "false") << ",\n"
         << "  \"start_enabled\": " << (state.start_enabled ? "true" : "false") << "\n"
         << "}\n";
  return true;
}

void print_usage() {
  std::wcerr << L"Usage: defgame_launcher [--catalog-file <path>] [--smoke-dump-state <path>] "
                L"[--adaptive-rules <path>] [--auto-start <game-id>] [--adapter-index <n>] "
                L"[--override-mode auto|prefer-speed|prefer-quality] [--style-prompt <text>] "
                L"[--session-report <path>]\n";
}

std::optional<LauncherOptions> parse_args(int argc, wchar_t** argv) {
  LauncherOptions options;
  options.catalog_file = default_catalog_path();
  options.adaptive_rules_file = default_adaptive_rules_path();
  options.compatibility_profiles_file = default_compatibility_profiles_path();
  options.inference_profiles_file = default_inference_profiles_path();
  options.accelerator_profiles_file = default_accelerator_profiles_path();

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
    } else if (arg == L"--adaptive-rules") {
      const auto value = require_value(L"--adaptive-rules");
      if (!value) {
        return std::nullopt;
      }
      options.adaptive_rules_file = std::filesystem::path(*value);
    } else if (arg == L"--compat-config") {
      const auto value = require_value(L"--compat-config");
      if (!value) {
        return std::nullopt;
      }
      options.compatibility_profiles_file = std::filesystem::path(*value);
    } else if (arg == L"--smoke-dump-state") {
      const auto value = require_value(L"--smoke-dump-state");
      if (!value) {
        return std::nullopt;
      }
      options.smoke_dump_state = std::filesystem::path(*value);
    } else if (arg == L"--auto-start") {
      const auto value = require_value(L"--auto-start");
      if (!value) {
        return std::nullopt;
      }
      options.auto_start_game_id = std::wstring(*value);
    } else if (arg == L"--adapter-index") {
      const auto value = require_value(L"--adapter-index");
      if (!value) {
        return std::nullopt;
      }
      options.adapter_index = std::stoi(std::wstring(*value));
      options.adapter_index_explicit = true;
    } else if (arg == L"--override-mode") {
      const auto value = require_value(L"--override-mode");
      if (!value) {
        return std::nullopt;
      }
      options.override_mode = std::wstring(*value);
    } else if (arg == L"--style-prompt") {
      const auto value = require_value(L"--style-prompt");
      if (!value) {
        return std::nullopt;
      }
      options.style_prompt = std::wstring(*value);
    } else if (arg == L"--session-report") {
      const auto value = require_value(L"--session-report");
      if (!value) {
        return std::nullopt;
      }
      options.session_report = std::filesystem::path(*value);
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
  window.setAdaptiveRulesPath(options->adaptive_rules_file);
  window.setCompatibilityProfilesPath(options->compatibility_profiles_file);
  window.setInferenceProfilesPath(options->inference_profiles_file);
  window.setAcceleratorProfilesPath(options->accelerator_profiles_file);
  const bool show_window = options->smoke_dump_state.empty() && options->auto_start_game_id.empty();
  if (!window.initialize(GetModuleHandleW(nullptr), show_window)) {
    std::wcerr << L"Failed to initialize launcher window.\n";
    return EXIT_FAILURE;
  }

  window.setRuntimeExePath(default_runtime_path());
  window.setSessionReportPath(
    options->session_report.empty() ? default_session_report_path() : options->session_report);

  if (!options->smoke_dump_state.empty()) {
    if (!write_smoke_dump(options->smoke_dump_state, window.snapshot())) {
      std::wcerr << L"Failed to write smoke dump.\n";
      return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
  }

  if (!options->auto_start_game_id.empty()) {
    if (!window.selectGameById(options->auto_start_game_id)) {
      std::wcerr << L"Unable to find game id: " << options->auto_start_game_id << L'\n';
      return EXIT_FAILURE;
    }
    if (options->adapter_index_explicit && !window.selectAdapterByIndex(options->adapter_index)) {
      std::wcerr << L"Unable to select adapter index: " << options->adapter_index << L'\n';
      return EXIT_FAILURE;
    }
    if (!window.selectOverrideMode(options->override_mode)) {
      std::wcerr << L"Unable to select override mode: " << options->override_mode << L'\n';
      return EXIT_FAILURE;
    }
    if (!options->style_prompt.empty()) {
      window.setStylePrompt(options->style_prompt);
    }
    return window.startSession() ? EXIT_SUCCESS : EXIT_FAILURE;
  }

  return window.run();
}
