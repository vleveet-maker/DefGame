#include "adaptive/profile_resolver.h"
#include "compatibility/compatibility_catalog.h"
#include "config/game_catalog.h"
#include "gpu/adapter_catalog.h"
#include "session/session_orchestrator.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <chrono>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <windows.h>

namespace {

using defgame::adaptive::AdaptiveDecision;
using defgame::compatibility::CompatibilityProfile;
using defgame::config::ConfiguredGame;
using defgame::gpu::GpuAdapterEntry;
using defgame::session::SessionLaunchRequest;
using defgame::session::SessionLaunchResult;

struct ProbeOptions {
  std::filesystem::path games_config;
  std::filesystem::path compatibility_config;
  std::filesystem::path adaptive_rules_config;
  std::filesystem::path runtime_exe;
  std::filesystem::path report_json;
  std::filesystem::path session_report;
  std::wstring game_id;
  std::wstring style_prompt{L"compatibility probe"};
  std::wstring override_mode{L"auto"};
  int adapter_index{0};
  bool dry_run{false};
};

struct RuntimeEvidence {
  std::string backend_kind{"unknown"};
  std::string accelerator_device{"unknown"};
  std::string artifact_kind{"unknown"};
  std::string style_prompt_mode{"unknown"};
  std::string render_mode{"unknown"};
  std::string provider{"unknown"};
  std::string model_id{"unknown"};
  std::string fallback_reason{};
  bool ai_active{false};
  bool report_found{false};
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

std::string read_file(const std::filesystem::path& path) {
  std::ifstream stream(path);
  std::string content(
    (std::istreambuf_iterator<char>(stream)),
    std::istreambuf_iterator<char>());
  return content;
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

bool extract_json_bool(const std::string& json, const std::string& key) {
  const auto key_pos = json.find("\"" + key + "\"");
  if (key_pos == std::string::npos) {
    return false;
  }

  const auto colon_pos = json.find(':', key_pos);
  if (colon_pos == std::string::npos) {
    return false;
  }

  const auto true_pos = json.find("true", colon_pos);
  return true_pos != std::string::npos && true_pos < json.find_first_of(",}\n", colon_pos);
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

std::filesystem::path default_adaptive_rules_path() {
  const auto exe_dir = module_directory();
  const auto candidate = exe_dir.parent_path().parent_path() / "config" / "adaptive_rules.ini";
  if (std::filesystem::exists(candidate)) {
    return candidate;
  }
  return std::filesystem::current_path() / "config" / "adaptive_rules.ini";
}

std::filesystem::path default_runtime_path() {
  return module_directory() / "defgame_app.exe";
}

void print_usage() {
  std::wcerr << L"Usage: defgame_compat_probe --game-id <id> --report-json <path> "
                L"[--games-config <path>] [--compat-config <path>] [--adaptive-rules <path>] "
                L"[--runtime-exe <path>] [--session-report <path>] [--adapter-index <n>] "
                L"[--style-prompt <text>] [--override-mode auto|prefer-speed|prefer-quality] "
                L"[--dry-run]\n";
}

std::optional<ProbeOptions> parse_args(int argc, wchar_t** argv) {
  ProbeOptions options;
  options.games_config = default_games_config_path();
  options.compatibility_config = default_compatibility_config_path();
  options.adaptive_rules_config = default_adaptive_rules_path();
  options.runtime_exe = default_runtime_path();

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

    if (arg == L"--game-id") {
      const auto value = require_value(L"--game-id");
      if (!value) {
        return std::nullopt;
      }
      options.game_id = std::wstring(*value);
    } else if (arg == L"--report-json") {
      const auto value = require_value(L"--report-json");
      if (!value) {
        return std::nullopt;
      }
      options.report_json = std::filesystem::path(*value);
    } else if (arg == L"--games-config") {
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
    } else if (arg == L"--adaptive-rules") {
      const auto value = require_value(L"--adaptive-rules");
      if (!value) {
        return std::nullopt;
      }
      options.adaptive_rules_config = std::filesystem::path(*value);
    } else if (arg == L"--runtime-exe") {
      const auto value = require_value(L"--runtime-exe");
      if (!value) {
        return std::nullopt;
      }
      options.runtime_exe = std::filesystem::path(*value);
    } else if (arg == L"--session-report") {
      const auto value = require_value(L"--session-report");
      if (!value) {
        return std::nullopt;
      }
      options.session_report = std::filesystem::path(*value);
    } else if (arg == L"--adapter-index") {
      const auto value = require_value(L"--adapter-index");
      if (!value) {
        return std::nullopt;
      }
      options.adapter_index = std::stoi(std::wstring(*value));
    } else if (arg == L"--style-prompt") {
      const auto value = require_value(L"--style-prompt");
      if (!value) {
        return std::nullopt;
      }
      options.style_prompt = std::wstring(*value);
    } else if (arg == L"--override-mode") {
      const auto value = require_value(L"--override-mode");
      if (!value) {
        return std::nullopt;
      }
      options.override_mode = std::wstring(*value);
    } else if (arg == L"--dry-run") {
      options.dry_run = true;
    } else {
      std::wcerr << L"Unknown argument: " << arg << L'\n';
      return std::nullopt;
    }
  }

  if (options.game_id.empty() || options.report_json.empty()) {
    return std::nullopt;
  }

  if (options.session_report.empty()) {
    const auto stem = options.report_json.stem().wstring();
    options.session_report = options.report_json.parent_path() / (stem + L"-session.json");
  }

  return options;
}

const ConfiguredGame* find_game(const std::vector<ConfiguredGame>& games, std::wstring_view game_id) {
  for (const auto& game : games) {
    if (game.id == game_id) {
      return &game;
    }
  }
  return nullptr;
}

GpuAdapterEntry synthetic_cpu_adapter() {
  GpuAdapterEntry entry;
  entry.display_name = L"CPU Functional Fallback";
  entry.quality_tier = L"safe";
  entry.execution_lane = L"cpu-functional";
  entry.is_integrated = true;
  return entry;
}

const GpuAdapterEntry& select_adapter(
  const std::vector<GpuAdapterEntry>& adapters,
  int adapter_index,
  GpuAdapterEntry& fallback_storage) {
  if (adapter_index >= 0 && adapter_index < static_cast<int>(adapters.size())) {
    return adapters[static_cast<std::size_t>(adapter_index)];
  }
  if (!adapters.empty()) {
    return adapters.front();
  }
  fallback_storage = synthetic_cpu_adapter();
  return fallback_storage;
}

CompatibilityProfile fallback_profile(std::wstring_view game_id) {
  CompatibilityProfile profile;
  profile.profile_id = L"compat.missing";
  profile.game_id = std::wstring(game_id);
  profile.support_tier = L"unknown";
  profile.validation_lane = L"ultra9-functional";
  profile.preferred_pipeline_mode = L"baseline";
  profile.preferred_provider = L"baseline";
  profile.preferred_profile_tier = L"safe";
  profile.preferred_backend = L"auto";
  profile.capture_source_override = L"desktop";
  profile.wrapper_hint = L"none";
  profile.notes_slug = L"compatibility-profile-missing";
  profile.minimum_probe_seconds = 5;
  return profile;
}

std::wstring choose_value(std::wstring value, std::wstring_view fallback) {
  if (value.empty()) {
    return std::wstring(fallback);
  }
  return value;
}

SessionLaunchRequest build_request(
  const ConfiguredGame& game,
  const GpuAdapterEntry& adapter,
  const CompatibilityProfile& profile,
  const AdaptiveDecision& decision,
  const ProbeOptions& options) {
  SessionLaunchRequest request;
  request.game_id = game.id;
  request.game_title = game.display_name;
  request.exe_path = game.exe_path;
  request.working_dir = game.working_dir;
  request.launch_args = game.launch_args;
  request.gpu_display_name = adapter.display_name;
  request.gpu_quality_tier = adapter.quality_tier;
  request.gpu_execution_lane = decision.execution_lane.empty() ? adapter.execution_lane : decision.execution_lane;
  request.game_pace_class = decision.pace_class.empty() ? game.pace_class : decision.pace_class;
  request.override_mode = decision.override_mode.empty() ? options.override_mode : decision.override_mode;
  request.effective_pipeline_mode = choose_value(profile.preferred_pipeline_mode, decision.pipeline_mode);
  request.effective_provider = choose_value(profile.preferred_provider, decision.provider);
  request.effective_profile_tier = choose_value(profile.preferred_profile_tier, decision.profile_tier);
  request.present_mode = L"compare-vertical";
  request.compatibility_profile_id = profile.profile_id;
  request.support_tier = profile.support_tier;
  request.validation_lane = profile.validation_lane;
  request.wrapper_hint = profile.wrapper_hint;
  request.notes_slug = profile.notes_slug;
  request.compatibility_evidence_path = options.report_json.wstring();
  request.adaptive_reason = decision.adaptive_reason;
  request.adaptive_source = L"compatibility-probe";
  request.allow_runtime_downgrade = decision.allow_runtime_downgrade;
  request.adaptive_target_min_fps = decision.target_min_fps;
  request.adaptive_max_latency_ms = decision.max_latency_ms;
  request.style_prompt = options.style_prompt;
  request.capture_source = choose_value(
    profile.capture_source_override,
    game.capture_source.empty() ? L"desktop" : game.capture_source);
  request.backend = choose_value(
    profile.preferred_backend,
    game.preferred_backend.empty() ? L"auto" : game.preferred_backend);
  request.runtime_report_path = (options.report_json.parent_path() / (request.game_id + L"-runtime.json")).wstring();
  request.runtime_duration_ms =
    static_cast<std::uint32_t>(std::max(profile.minimum_probe_seconds, 5) * 1000);

  if (request.effective_pipeline_mode == L"bypass") {
    request.effective_provider = L"bypass";
    request.effective_profile_tier = L"safe";
  } else if (request.effective_pipeline_mode == L"baseline") {
    request.effective_provider = request.effective_provider.empty() ? L"baseline" : request.effective_provider;
  }

  return request;
}

bool wait_for_file(const std::filesystem::path& path, std::chrono::milliseconds timeout) {
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < deadline) {
    if (std::filesystem::exists(path)) {
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
  return std::filesystem::exists(path);
}

RuntimeEvidence load_runtime_evidence(const std::filesystem::path& runtime_report_path) {
  RuntimeEvidence evidence;
  if (!std::filesystem::exists(runtime_report_path)) {
    return evidence;
  }

  const auto json = read_file(runtime_report_path);
  evidence.backend_kind = extract_json_string(json, "backend_kind");
  evidence.accelerator_device = extract_json_string(json, "accelerator_device");
  evidence.artifact_kind = extract_json_string(json, "artifact_kind");
  evidence.style_prompt_mode = extract_json_string(json, "style_prompt_mode");
  evidence.render_mode = extract_json_string(json, "render_mode");
  evidence.provider = extract_json_string(json, "provider");
  evidence.model_id = extract_json_string(json, "model_id");
  evidence.fallback_reason = extract_json_string(json, "fallback_reason");
  evidence.ai_active = extract_json_bool(json, "ai_active");
  evidence.report_found = true;
  return evidence;
}

bool write_probe_report(
  const ProbeOptions& options,
  const CompatibilityProfile& profile,
  const SessionLaunchRequest& request,
  const SessionLaunchResult& result,
  const RuntimeEvidence& runtime_evidence,
  std::string_view failure_reason,
  bool runtime_started) {
  if (options.report_json.has_parent_path()) {
    std::filesystem::create_directories(options.report_json.parent_path());
  }

  std::ofstream stream(options.report_json, std::ios::trunc);
  if (!stream.is_open()) {
    return false;
  }

  stream << std::boolalpha;
  stream << "{\n"
         << "  \"game_id\": \"" << to_utf8(request.game_id) << "\",\n"
         << "  \"game_title\": \"" << to_utf8(request.game_title) << "\",\n"
         << "  \"compatibility_profile_id\": \"" << to_utf8(profile.profile_id) << "\",\n"
         << "  \"support_tier\": \"" << to_utf8(profile.support_tier) << "\",\n"
         << "  \"validation_lane\": \"" << to_utf8(profile.validation_lane) << "\",\n"
         << "  \"session_started\": " << result.session_started << ",\n"
         << "  \"runtime_started\": " << runtime_started << ",\n"
         << "  \"effective_pipeline_mode\": \"" << to_utf8(request.effective_pipeline_mode) << "\",\n"
         << "  \"effective_provider\": \"" << to_utf8(request.effective_provider) << "\",\n"
         << "  \"effective_profile_tier\": \"" << to_utf8(request.effective_profile_tier) << "\",\n"
         << "  \"backend_kind\": \"" << runtime_evidence.backend_kind << "\",\n"
         << "  \"accelerator_device\": \"" << runtime_evidence.accelerator_device << "\",\n"
         << "  \"artifact_kind\": \"" << runtime_evidence.artifact_kind << "\",\n"
         << "  \"style_prompt_mode\": \"" << runtime_evidence.style_prompt_mode << "\",\n"
         << "  \"runtime_provider\": \"" << runtime_evidence.provider << "\",\n"
         << "  \"runtime_model_id\": \"" << runtime_evidence.model_id << "\",\n"
         << "  \"render_mode\": \"" << runtime_evidence.render_mode << "\",\n"
         << "  \"runtime_fallback_reason\": \"" << runtime_evidence.fallback_reason << "\",\n"
         << "  \"runtime_ai_active\": " << (runtime_evidence.ai_active ? "true" : "false") << ",\n"
         << "  \"runtime_report_found\": " << (runtime_evidence.report_found ? "true" : "false") << ",\n"
         << "  \"present_mode\": \"" << to_utf8(request.present_mode) << "\",\n"
         << "  \"capture_source\": \"" << to_utf8(request.capture_source) << "\",\n"
        << "  \"capture_target_pid\": " << result.capture_target_pid << ",\n"
        << "  \"wrapper_hint\": \"" << to_utf8(profile.wrapper_hint) << "\",\n"
        << "  \"session_file\": \"" << to_utf8(result.session_file) << "\",\n"
        << "  \"session_report_path\": \"" << options.session_report.string() << "\",\n"
        << "  \"compatibility_evidence_path\": \"" << options.report_json.string() << "\",\n"
         << "  \"runtime_report_path\": \"" << to_utf8(request.runtime_report_path) << "\",\n"
         << "  \"failure_reason\": \"" << failure_reason << "\"\n"
         << "}\n";
  return stream.good();
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  const auto options = parse_args(argc, argv);
  if (!options) {
    print_usage();
    return EXIT_FAILURE;
  }

  const auto games = defgame::config::LoadGameCatalog(options->games_config.wstring());
  const auto* game = find_game(games, options->game_id);
  if (game == nullptr) {
    std::wcerr << L"Unable to find game id: " << options->game_id << L'\n';
    return EXIT_FAILURE;
  }

  const auto profiles = defgame::compatibility::LoadCompatibilityProfiles(options->compatibility_config.wstring());
  CompatibilityProfile missing_profile_storage;
  const CompatibilityProfile* profile = defgame::compatibility::FindCompatibilityProfileByGameId(profiles, options->game_id);
  if (profile == nullptr) {
    missing_profile_storage = fallback_profile(options->game_id);
    profile = &missing_profile_storage;
  }

  const auto adapters = defgame::gpu::LoadGpuAdapterEntries();
  GpuAdapterEntry fallback_adapter_storage;
  const auto& adapter = select_adapter(adapters, options->adapter_index, fallback_adapter_storage);
  const auto adaptive_rules = std::filesystem::exists(options->adaptive_rules_config)
                                ? defgame::adaptive::LoadAdaptiveRules(options->adaptive_rules_config.wstring())
                                : std::vector<defgame::adaptive::AdaptiveRule>{};
  const auto decision = defgame::adaptive::ResolveAdaptiveDecision(*game, adapter, adaptive_rules, options->override_mode);
  const auto request = build_request(*game, adapter, *profile, decision, *options);

  if (options->dry_run) {
    const SessionLaunchResult result{};
    if (!write_probe_report(*options, *profile, request, result, RuntimeEvidence{}, "dry_run", false)) {
      std::wcerr << L"Failed to write dry-run report.\n";
      return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
  }

  if (!std::filesystem::exists(options->runtime_exe)) {
    SessionLaunchResult result{};
    (void)write_probe_report(*options, *profile, request, result, RuntimeEvidence{}, "runtime_exe_missing", false);
    std::wcerr << L"Runtime executable not found: " << options->runtime_exe << L'\n';
    return EXIT_FAILURE;
  }

  defgame::session::SessionOrchestrator orchestrator;
  {
    std::error_code cleanup_error;
    std::filesystem::remove(request.runtime_report_path, cleanup_error);
    std::filesystem::remove(options->session_report, cleanup_error);
    std::filesystem::remove(options->report_json, cleanup_error);
  }
  const bool launched = orchestrator.Launch(request, options->runtime_exe.wstring(), options->session_report.wstring());
  const auto& result = orchestrator.last_result();
  const std::string failure_reason = launched
                                       ? to_utf8(result.failure_reason)
                                       : (result.failure_reason.empty() ? "launch_failed" : to_utf8(result.failure_reason));
  const auto runtime_report_path = std::filesystem::path(request.runtime_report_path);
  const auto runtime_startup_grace = request.effective_pipeline_mode == L"ai"
                                       ? std::chrono::minutes(5)
                                       : std::chrono::milliseconds(4000);
  const auto runtime_wait_budget =
    std::chrono::milliseconds(static_cast<int>(request.runtime_duration_ms)) + runtime_startup_grace;
  const bool runtime_report_ready = wait_for_file(runtime_report_path, runtime_wait_budget);
  const auto runtime_evidence = runtime_report_ready ? load_runtime_evidence(runtime_report_path) : RuntimeEvidence{};

  if (!write_probe_report(
        *options,
        *profile,
        request,
        result,
        runtime_evidence,
        failure_reason,
        result.runtime_pid != 0)) {
    std::wcerr << L"Failed to write compatibility report.\n";
    return EXIT_FAILURE;
  }

  return launched ? EXIT_SUCCESS : EXIT_FAILURE;
}
