#include "session/session_request.h"

#include <filesystem>
#include <fstream>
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

  stream << "{\n"
         << "  \"game_id\": \"" << escape_json(to_utf8(request.game_id)) << "\",\n"
         << "  \"game_title\": \"" << escape_json(to_utf8(request.game_title)) << "\",\n"
         << "  \"exe_path\": \"" << escape_json(to_utf8(request.exe_path)) << "\",\n"
         << "  \"working_dir\": \"" << escape_json(to_utf8(request.working_dir)) << "\",\n"
         << "  \"launch_args\": \"" << escape_json(to_utf8(request.launch_args)) << "\",\n"
         << "  \"gpu_display_name\": \"" << escape_json(to_utf8(request.gpu_display_name)) << "\",\n"
         << "  \"gpu_quality_tier\": \"" << escape_json(to_utf8(request.gpu_quality_tier)) << "\",\n"
         << "  \"style_prompt\": \"" << escape_json(to_utf8(request.style_prompt)) << "\",\n"
         << "  \"capture_source\": \"" << escape_json(to_utf8(request.capture_source)) << "\",\n"
         << "  \"backend\": \"" << escape_json(to_utf8(request.backend)) << "\"\n"
         << "}\n";
  return stream.good();
}

}  // namespace defgame::session
