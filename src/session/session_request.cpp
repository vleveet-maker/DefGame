#include "session/session_request.h"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <string>

#include <windows.h>

namespace defgame::session {

namespace {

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

}  // namespace

bool WriteActiveSessionJson(const SessionLaunchRequest& request, std::wstring_view output_path) {
  if (output_path.empty()) {
    return false;
  }

  const std::filesystem::path session_path{std::wstring(output_path)};
  if (session_path.has_parent_path()) {
    std::filesystem::create_directories(session_path.parent_path());
  }

  std::ofstream stream(session_path, std::ios::trunc);
  if (!stream.is_open()) {
    return false;
  }

  stream << std::fixed << std::setprecision(2);
  stream << "{\n"
         << "  \"game_id\": \"" << escape_json(to_utf8(request.game_id)) << "\",\n"
         << "  \"game_title\": \"" << escape_json(to_utf8(request.game_title)) << "\",\n"
         << "  \"exe_path\": \"" << escape_json(to_utf8(request.exe_path)) << "\",\n"
         << "  \"working_dir\": \"" << escape_json(to_utf8(request.working_dir)) << "\",\n"
         << "  \"launch_args\": \"" << escape_json(to_utf8(request.launch_args)) << "\",\n"
         << "  \"gpu_display_name\": \"" << escape_json(to_utf8(request.gpu_display_name)) << "\",\n"
         << "  \"gpu_quality_tier\": \"" << escape_json(to_utf8(request.gpu_quality_tier)) << "\",\n"
         << "  \"gpu_execution_lane\": \"" << escape_json(to_utf8(request.gpu_execution_lane)) << "\",\n"
         << "  \"game_pace_class\": \"" << escape_json(to_utf8(request.game_pace_class)) << "\",\n"
         << "  \"override_mode\": \"" << escape_json(to_utf8(request.override_mode)) << "\",\n"
         << "  \"effective_pipeline_mode\": \"" << escape_json(to_utf8(request.effective_pipeline_mode)) << "\",\n"
         << "  \"effective_provider\": \"" << escape_json(to_utf8(request.effective_provider)) << "\",\n"
         << "  \"effective_profile_tier\": \"" << escape_json(to_utf8(request.effective_profile_tier)) << "\",\n"
         << "  \"present_mode\": \"" << escape_json(to_utf8(request.present_mode)) << "\",\n"
         << "  \"compatibility_profile_id\": \""
         << escape_json(to_utf8(request.compatibility_profile_id)) << "\",\n"
         << "  \"support_tier\": \"" << escape_json(to_utf8(request.support_tier)) << "\",\n"
         << "  \"validation_lane\": \"" << escape_json(to_utf8(request.validation_lane)) << "\",\n"
         << "  \"wrapper_hint\": \"" << escape_json(to_utf8(request.wrapper_hint)) << "\",\n"
         << "  \"notes_slug\": \"" << escape_json(to_utf8(request.notes_slug)) << "\",\n"
         << "  \"compatibility_evidence_path\": \""
         << escape_json(to_utf8(request.compatibility_evidence_path)) << "\",\n"
         << "  \"adaptive_reason\": \"" << escape_json(to_utf8(request.adaptive_reason)) << "\",\n"
         << "  \"adaptive_source\": \"" << escape_json(to_utf8(request.adaptive_source)) << "\",\n"
         << "  \"allow_runtime_downgrade\": " << (request.allow_runtime_downgrade ? "true" : "false") << ",\n"
         << "  \"adaptive_target_min_fps\": " << request.adaptive_target_min_fps << ",\n"
         << "  \"adaptive_max_latency_ms\": " << request.adaptive_max_latency_ms << ",\n"
         << "  \"style_prompt\": \"" << escape_json(to_utf8(request.style_prompt)) << "\",\n"
         << "  \"capture_source\": \"" << escape_json(to_utf8(request.capture_source)) << "\",\n"
         << "  \"capture_target_pid\": " << request.capture_target_pid << ",\n"
         << "  \"backend\": \"" << escape_json(to_utf8(request.backend)) << "\",\n"
         << "  \"inference_config_path\": \"" << escape_json(to_utf8(request.inference_config_path)) << "\",\n"
         << "  \"accelerator_config_path\": \"" << escape_json(to_utf8(request.accelerator_config_path)) << "\",\n"
         << "  \"runtime_report_path\": \"" << escape_json(to_utf8(request.runtime_report_path)) << "\",\n"
         << "  \"runtime_duration_ms\": " << request.runtime_duration_ms << "\n"
         << "}\n";
  return stream.good();
}

}  // namespace defgame::session
