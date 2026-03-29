#include "test_paths.h"

#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::filesystem::path current_directory() {
  std::vector<wchar_t> buffer(MAX_PATH);
  const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
}

std::string read_file(const std::filesystem::path& path) {
  std::ifstream stream(path);
  std::ostringstream buffer;
  buffer << stream.rdbuf();
  return buffer.str();
}

bool contains_marker(const std::string& text, const std::string& marker) {
  return text.find(marker) != std::string::npos;
}

std::wstring quote_argument(std::wstring_view value) {
  if (value.empty()) {
    return L"\"\"";
  }
  if (value.find_first_of(L" \t\"") == std::wstring_view::npos) {
    return std::wstring(value);
  }

  std::wstring quoted;
  quoted.push_back(L'"');
  std::size_t backslash_count = 0;
  for (const wchar_t character : value) {
    if (character == L'\\') {
      ++backslash_count;
      continue;
    }
    if (character == L'"') {
      quoted.append(backslash_count * 2 + 1, L'\\');
      quoted.push_back(L'"');
      backslash_count = 0;
      continue;
    }
    if (backslash_count > 0) {
      quoted.append(backslash_count, L'\\');
      backslash_count = 0;
    }
    quoted.push_back(character);
  }
  if (backslash_count > 0) {
    quoted.append(backslash_count * 2, L'\\');
  }
  quoted.push_back(L'"');
  return quoted;
}

bool write_catalog(
  const std::filesystem::path& catalog_path,
  const std::filesystem::path& fake_game_path,
  const std::filesystem::path& ready_file_path,
  const std::filesystem::path& working_directory) {
  std::ofstream stream(catalog_path, std::ios::trunc);
  if (!stream.is_open()) {
    return false;
  }

  stream << "[game.fake_game]\n"
         << "id=fake-game\n"
         << "display_name=Fake Game\n"
         << "exe_path=" << fake_game_path.string() << "\n"
         << "working_dir=" << working_directory.string() << "\n"
         << "launch_args=--ready-file \"" << ready_file_path.string() << "\"\n"
         << "capture_source=test-window\n"
         << "preferred_backend=auto\n"
         << "default_profile=safe\n"
         << "pace_class=slow\n"
         << "cpu_profile=safe\n"
         << "rtx_profile=high\n"
         << "allow_bypass_on_cpu=false\n";
  return stream.good();
}

bool run_probe(
  const std::filesystem::path& probe_path,
  const std::wstring& command,
  const std::filesystem::path& working_directory,
  DWORD& exit_code) {
  STARTUPINFOW startup_info{};
  startup_info.cb = sizeof(startup_info);

  std::vector<wchar_t> mutable_command(command.begin(), command.end());
  mutable_command.push_back(L'\0');

  PROCESS_INFORMATION process_info{};
  const BOOL created = CreateProcessW(
    probe_path.wstring().c_str(),
    mutable_command.data(),
    nullptr,
    nullptr,
    FALSE,
    CREATE_NO_WINDOW,
    nullptr,
    working_directory.wstring().c_str(),
    &startup_info,
    &process_info);
  if (!created) {
    return false;
  }

  WaitForSingleObject(process_info.hProcess, INFINITE);
  GetExitCodeProcess(process_info.hProcess, &exit_code);
  CloseHandle(process_info.hThread);
  CloseHandle(process_info.hProcess);
  return true;
}

}  // namespace

int main() {
  const auto exe_dir = current_directory();
  const auto probe_path = exe_dir / "defgame_compat_probe.exe";
  const auto fake_game_path = exe_dir / "fake_game_fixture.exe";
  const auto runtime_path = exe_dir / "defgame_app.exe";
  const auto report_path = exe_dir / ("phase5-compat-report-" + std::to_string(GetCurrentProcessId()) + ".json");
  const auto session_report_path =
    exe_dir / ("phase5-compat-session-" + std::to_string(GetCurrentProcessId()) + ".json");
  const auto catalog_path = exe_dir / ("phase5-compat-catalog-" + std::to_string(GetCurrentProcessId()) + ".ini");
  const auto ready_file = exe_dir / ("phase5-compat-ready-" + std::to_string(GetCurrentProcessId()) + ".txt");
  const auto compatibility_fixture = defgame::tests::FixtureRoot(exe_dir) / "compatibility_profiles.ini";

  std::filesystem::remove(report_path);
  std::filesystem::remove(session_report_path);
  std::filesystem::remove(catalog_path);
  std::filesystem::remove(ready_file);

  if (!write_catalog(catalog_path, fake_game_path, ready_file, exe_dir)) {
    std::cerr << "Failed to write compatibility catalog fixture.\n";
    return EXIT_FAILURE;
  }

  const std::wstring command =
    quote_argument(probe_path.wstring()) +
    L" --game-id fake-game --games-config " + quote_argument(catalog_path.wstring()) +
    L" --compat-config " + quote_argument(compatibility_fixture.wstring()) +
    L" --runtime-exe " + quote_argument(runtime_path.wstring()) +
    L" --session-report " + quote_argument(session_report_path.wstring()) +
    L" --report-json " + quote_argument(report_path.wstring()) +
    L" --style-prompt " + quote_argument(L"functional smoke");

  DWORD exit_code = 0;
  if (!run_probe(probe_path, command, exe_dir, exit_code) || exit_code != EXIT_SUCCESS) {
    std::cerr << "defgame_compat_probe failed with exit code " << exit_code << ".\n";
    return EXIT_FAILURE;
  }

  if (!std::filesystem::exists(report_path)) {
    std::cerr << "Compatibility report was not created.\n";
    return EXIT_FAILURE;
  }

  const std::string report_json = read_file(report_path);
  if (!contains_marker(report_json, "\"game_id\": \"fake-game\"") ||
      !contains_marker(report_json, "\"support_tier\": \"supported-functional\"") ||
      !contains_marker(report_json, "\"validation_lane\": \"ultra9-functional\"") ||
      !contains_marker(report_json, "\"session_started\": true") ||
      !contains_marker(report_json, "\"runtime_started\": true") ||
      !contains_marker(report_json, "\"runtime_report_found\": true") ||
      !contains_marker(report_json, "\"backend_kind\": \"baseline\"") ||
      !contains_marker(report_json, "\"render_mode\": \"baseline\"") ||
      !contains_marker(report_json, "\"effective_pipeline_mode\": \"baseline\"") ||
      !contains_marker(report_json, "\"effective_provider\": \"baseline\"") ||
      !contains_marker(report_json, "\"present_mode\": \"compare-vertical\"") ||
      !contains_marker(report_json, "\"wrapper_hint\": \"none\"") ||
      !contains_marker(report_json, "\"failure_reason\": \"\"")) {
    std::cerr << "Compatibility report is missing required markers.\nJSON:\n" << report_json << '\n';
    return EXIT_FAILURE;
  }

  const std::string session_report_json = read_file(session_report_path);
  if (!contains_marker(session_report_json, "\"compatibility_profile_id\": \"compat.fake_game\"") ||
      !contains_marker(session_report_json, "\"support_tier\": \"supported-functional\"") ||
      !contains_marker(session_report_json, "\"present_mode\": \"compare-vertical\"") ||
      !contains_marker(session_report_json, "\"notes_slug\": \"fake-game-smoke\"")) {
    std::cerr << "Session report is missing compatibility metadata.\nJSON:\n" << session_report_json << '\n';
    return EXIT_FAILURE;
  }

  std::filesystem::remove(report_path);
  std::filesystem::remove(session_report_path);
  std::filesystem::remove(catalog_path);
  std::filesystem::remove(ready_file);
  return EXIT_SUCCESS;
}
