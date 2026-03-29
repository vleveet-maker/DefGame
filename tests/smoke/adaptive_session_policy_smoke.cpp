#include "test_paths.h"

#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::filesystem::path current_directory() {
  std::vector<wchar_t> buffer(MAX_PATH);
  const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
}

std::string read_all(HANDLE handle) {
  std::string output;
  char chunk[512];
  DWORD bytes_read = 0;
  while (ReadFile(handle, chunk, sizeof(chunk), &bytes_read, nullptr) && bytes_read > 0) {
    output.append(chunk, chunk + bytes_read);
  }
  return output;
}

std::string read_file(const std::filesystem::path& path) {
  std::ifstream stream(path);
  std::ostringstream buffer;
  buffer << stream.rdbuf();
  return buffer.str();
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

bool contains_marker(const std::string& json, const std::string& marker) {
  return json.find(marker) != std::string::npos;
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

  stream << "[game.fast_game]\n"
         << "id=fast-game\n"
         << "display_name=Fast Game\n"
         << "exe_path=" << fake_game_path.string() << "\n"
         << "working_dir=" << working_directory.string() << "\n"
         << "launch_args=--ready-file \"" << ready_file_path.string() << "\"\n"
         << "capture_source=desktop\n"
         << "preferred_backend=auto\n"
         << "default_profile=balanced\n"
         << "pace_class=fast\n"
         << "cpu_profile=safe\n"
         << "rtx_profile=high\n"
         << "allow_bypass_on_cpu=true\n";
  return stream.good();
}

bool run_process(
  const std::filesystem::path& executable_path,
  const std::wstring& command_line,
  const std::filesystem::path& working_directory,
  std::string& output) {
  SECURITY_ATTRIBUTES attrs{};
  attrs.nLength = sizeof(attrs);
  attrs.bInheritHandle = TRUE;

  HANDLE read_pipe = nullptr;
  HANDLE write_pipe = nullptr;
  if (!CreatePipe(&read_pipe, &write_pipe, &attrs, 0)) {
    return false;
  }

  SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);

  STARTUPINFOW startup_info{};
  startup_info.cb = sizeof(startup_info);
  startup_info.dwFlags = STARTF_USESTDHANDLES;
  startup_info.hStdOutput = write_pipe;
  startup_info.hStdError = write_pipe;

  std::vector<wchar_t> mutable_command(command_line.begin(), command_line.end());
  mutable_command.push_back(L'\0');

  PROCESS_INFORMATION process_info{};
  const BOOL created = CreateProcessW(
    executable_path.wstring().c_str(),
    mutable_command.data(),
    nullptr,
    nullptr,
    TRUE,
    CREATE_NO_WINDOW,
    nullptr,
    working_directory.wstring().c_str(),
    &startup_info,
    &process_info);

  CloseHandle(write_pipe);

  if (!created) {
    CloseHandle(read_pipe);
    return false;
  }

  WaitForSingleObject(process_info.hProcess, INFINITE);
  DWORD exit_code = 0;
  GetExitCodeProcess(process_info.hProcess, &exit_code);
  output = read_all(read_pipe);

  CloseHandle(process_info.hThread);
  CloseHandle(process_info.hProcess);
  CloseHandle(read_pipe);
  return exit_code == EXIT_SUCCESS;
}

std::string run_launcher_case(
  const std::filesystem::path& launcher_path,
  const std::filesystem::path& catalog_path,
  const std::filesystem::path& report_path,
  std::wstring_view override_mode,
  std::string& output) {
  std::wstring command =
    quote_argument(launcher_path.wstring()) +
    L" --catalog-file " + quote_argument(catalog_path.wstring()) +
    L" --auto-start fast-game --adapter-index 0 --override-mode " + quote_argument(override_mode) +
    L" --style-prompt " + quote_argument(L"grim remaster") +
    L" --session-report " + quote_argument(report_path.wstring());

  if (!run_process(launcher_path, command, launcher_path.parent_path(), output)) {
    return {};
  }

  const std::string report_json = read_file(report_path);
  const auto session_file = extract_json_string(report_json, "session_file");
  if (session_file.empty()) {
    return {};
  }

  return read_file(std::filesystem::path(session_file));
}

}  // namespace

int main() {
  const auto exe_dir = current_directory();
  const auto launcher_path = exe_dir / "defgame_launcher.exe";
  const auto benchmark_path = exe_dir / "defgame_benchmark.exe";
  const auto fake_game_path = exe_dir / "fake_game_fixture.exe";
  const auto inference_fixture = defgame::tests::FixtureRoot(exe_dir) / "inference_profiles.ini";
  const auto catalog_path =
    exe_dir / ("phase4-adaptive-catalog-" + std::to_string(GetCurrentProcessId()) + ".ini");
  const auto ready_file =
    exe_dir / ("phase4-adaptive-ready-" + std::to_string(GetCurrentProcessId()) + ".txt");
  const auto auto_report =
    exe_dir / ("phase4-adaptive-auto-" + std::to_string(GetCurrentProcessId()) + ".json");
  const auto speed_report =
    exe_dir / ("phase4-adaptive-speed-" + std::to_string(GetCurrentProcessId()) + ".json");
  const auto quality_report =
    exe_dir / ("phase4-adaptive-quality-" + std::to_string(GetCurrentProcessId()) + ".json");
  const auto benchmark_report =
    exe_dir / ("phase4-adaptive-benchmark-" + std::to_string(GetCurrentProcessId()) + ".json");

  std::filesystem::remove(catalog_path);
  std::filesystem::remove(ready_file);
  std::filesystem::remove(auto_report);
  std::filesystem::remove(speed_report);
  std::filesystem::remove(quality_report);
  std::filesystem::remove(benchmark_report);

  if (!write_catalog(catalog_path, fake_game_path, ready_file, exe_dir)) {
    std::cerr << "Failed to write adaptive catalog fixture.\n";
    return EXIT_FAILURE;
  }

  std::string output;
  const std::string auto_session = run_launcher_case(launcher_path, catalog_path, auto_report, L"auto", output);
  if (auto_session.empty()) {
    std::cerr << "Launcher auto case failed.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  const std::string speed_session =
    run_launcher_case(launcher_path, catalog_path, speed_report, L"prefer-speed", output);
  if (speed_session.empty()) {
    std::cerr << "Launcher prefer-speed case failed.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  const std::string quality_session =
    run_launcher_case(launcher_path, catalog_path, quality_report, L"prefer-quality", output);
  if (quality_session.empty()) {
    std::cerr << "Launcher prefer-quality case failed.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  for (const auto* required_key : {
         "\"effective_pipeline_mode\"",
         "\"effective_provider\"",
         "\"effective_profile_tier\"",
         "\"present_mode\"",
         "\"override_mode\"",
         "\"adaptive_reason\"",
         "\"adaptive_source\"",
         "\"allow_runtime_downgrade\""}) {
    if (!contains_marker(auto_session, required_key)) {
      std::cerr << "Auto session JSON is missing required adaptive metadata.\nJSON:\n" << auto_session << '\n';
      return EXIT_FAILURE;
    }
  }

  if (!contains_marker(auto_session, "\"override_mode\": \"auto\"") ||
      !contains_marker(auto_session, "\"present_mode\": \"compare-vertical\"") ||
      !contains_marker(speed_session, "\"override_mode\": \"prefer-speed\"") ||
      !contains_marker(speed_session, "\"present_mode\": \"compare-vertical\"") ||
      !contains_marker(quality_session, "\"override_mode\": \"prefer-quality\"") ||
      !contains_marker(quality_session, "\"present_mode\": \"compare-vertical\"")) {
    std::cerr << "Launcher did not persist override mode metadata.\n";
    return EXIT_FAILURE;
  }

  const auto auto_pipeline = extract_json_string(auto_session, "effective_pipeline_mode");
  const auto auto_profile = extract_json_string(auto_session, "effective_profile_tier");
  const auto speed_pipeline = extract_json_string(speed_session, "effective_pipeline_mode");
  const auto speed_profile = extract_json_string(speed_session, "effective_profile_tier");
  const auto speed_reason = extract_json_string(speed_session, "adaptive_reason");
  const auto quality_pipeline = extract_json_string(quality_session, "effective_pipeline_mode");
  const auto quality_profile = extract_json_string(quality_session, "effective_profile_tier");
  const auto quality_reason = extract_json_string(quality_session, "adaptive_reason");

  if (speed_pipeline == auto_pipeline && speed_profile == auto_profile) {
    std::cerr << "Prefer-speed did not change the effective adaptive decision.\n";
    return EXIT_FAILURE;
  }

  if ((quality_pipeline.empty() && quality_profile.empty()) ||
      (quality_pipeline == speed_pipeline && quality_profile == speed_profile && quality_reason == speed_reason)) {
    std::cerr << "Prefer-quality did not persist a distinct adaptive metadata combination.\n";
    return EXIT_FAILURE;
  }

  std::wstring benchmark_command =
    quote_argument(benchmark_path.wstring()) +
    L" --source test-window --backend auto --frames 90 --warmup-frames 10 " +
    L"--report-json " + quote_argument(benchmark_report.wstring()) +
    L" --pipeline ai --provider cpu --profile-tier safe " +
    L"--style-prompt " + quote_argument(L"grim remaster") +
    L" --inference-config " + quote_argument(inference_fixture.wstring()) +
    L" --execution-lane cpu-functional --game-pace fast --override-mode auto " +
    L"--adaptive-reason smoke --adaptive-source adaptive-session-smoke " +
    L"--allow-runtime-downgrade on --target-min-fps 999 --max-latency-ms 1";

  if (!run_process(benchmark_path, benchmark_command, exe_dir, output)) {
    std::cerr << "Adaptive benchmark case failed.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  const std::string benchmark_json = read_file(benchmark_report);
  if (!contains_marker(benchmark_json, "\"adaptive_runtime_event\": \"downgraded_") ||
      !contains_marker(benchmark_json, "\"execution_lane\": \"cpu-functional\"") ||
      !contains_marker(benchmark_json, "\"game_pace_class\": \"fast\"")) {
    std::cerr << "Benchmark JSON missing adaptive runtime downgrade metadata.\nJSON:\n" << benchmark_json << '\n';
    return EXIT_FAILURE;
  }

  std::filesystem::remove(catalog_path);
  std::filesystem::remove(ready_file);
  std::filesystem::remove(auto_report);
  std::filesystem::remove(speed_report);
  std::filesystem::remove(quality_report);
  std::filesystem::remove(benchmark_report);
  return EXIT_SUCCESS;
}
