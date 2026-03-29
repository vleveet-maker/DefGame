#include "test_paths.h"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr const char* kJsonKeys[] = {
  "fps_avg",
  "fps_min",
  "frame_ms_p95",
  "latency_ms_avg",
  "backend",
  "source",
  "frame_count",
  "present_mode",
  "pipeline_mode",
  "provider",
  "model_id",
  "backend_kind",
  "accelerator_device",
  "artifact_kind",
  "render_mode",
  "fallback_reason",
  "style_prompt_mode",
  "style_prompt_applied",
  "ai_active",
};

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

bool contains_all_keys(const std::string& json) {
  for (const auto* key : kJsonKeys) {
    if (json.find(std::string{"\""} + key + '"') == std::string::npos) {
      return false;
    }
  }
  return true;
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

std::wstring widen_ascii(std::string_view value) {
  return std::wstring(value.begin(), value.end());
}

bool run_benchmark(const std::string& arguments, std::string& output) {
  SECURITY_ATTRIBUTES attrs{};
  attrs.nLength = sizeof(attrs);
  attrs.bInheritHandle = TRUE;

  HANDLE read_pipe = nullptr;
  HANDLE write_pipe = nullptr;
  if (!CreatePipe(&read_pipe, &write_pipe, &attrs, 0)) {
    return false;
  }

  SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);

  const auto benchmark_path = current_directory() / "defgame_benchmark.exe";
  STARTUPINFOW startup_info{};
  startup_info.cb = sizeof(startup_info);
  startup_info.dwFlags = STARTF_USESTDHANDLES;
  startup_info.hStdOutput = write_pipe;
  startup_info.hStdError = write_pipe;

  const std::wstring command_string = quote_argument(benchmark_path.wstring()) + L" " + widen_ascii(arguments);
  std::vector<wchar_t> mutable_command(command_string.begin(), command_string.end());
  mutable_command.push_back('\0');

  PROCESS_INFORMATION process_info{};
  const BOOL created = CreateProcessW(
    nullptr,
    mutable_command.data(),
    nullptr,
    nullptr,
    TRUE,
    CREATE_NO_WINDOW,
    nullptr,
    current_directory().wstring().c_str(),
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

}  // namespace

int main() {
  const auto exe_dir = current_directory();
  const auto fixture_root = defgame::tests::FixtureRoot(exe_dir);
  const auto fixture_path = fixture_root / "inference_profiles.ini";
  const auto accelerator_fixture = fixture_root / "accelerator_backends.ini";
  const auto baseline_report = exe_dir / ("benchmark-baseline-" + std::to_string(GetCurrentProcessId()) + ".json");
  const auto ai_report = exe_dir / ("benchmark-ai-" + std::to_string(GetCurrentProcessId()) + ".json");
  const auto bypass_report = exe_dir / ("benchmark-bypass-" + std::to_string(GetCurrentProcessId()) + ".json");

  std::string output;

  std::ostringstream baseline_args;
  baseline_args << "--source test-window --backend auto --frames 60 --warmup-frames 5 "
                << "--report-json \"" << baseline_report.string() << "\" --pipeline baseline "
                << "--inference-config \"" << fixture_path.string() << "\" "
                << "--accelerator-config \"" << accelerator_fixture.string() << '"';
  if (!run_benchmark(baseline_args.str(), output)) {
    std::cerr << "Baseline benchmark failed.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  std::ostringstream ai_args;
  ai_args << "--source test-window --backend auto --frames 60 --warmup-frames 5 "
          << "--report-json \"" << ai_report.string() << "\" --pipeline ai --provider cpu "
          << "--profile-tier safe --style-prompt \"grim remaster\" "
          << "--inference-config \"" << fixture_path.string() << "\" "
          << "--accelerator-config \"" << accelerator_fixture.string() << '"';
  if (!run_benchmark(ai_args.str(), output)) {
    std::cerr << "AI benchmark failed.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  std::ostringstream bypass_args;
  bypass_args << "--source test-window --backend auto --frames 60 --warmup-frames 5 "
              << "--report-json \"" << bypass_report.string() << "\" --pipeline bypass "
              << "--inference-config \"" << fixture_path.string() << "\" "
              << "--accelerator-config \"" << accelerator_fixture.string() << '"';
  if (!run_benchmark(bypass_args.str(), output)) {
    std::cerr << "Bypass benchmark failed.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  const std::string baseline_json = read_file(baseline_report);
  const std::string ai_json = read_file(ai_report);
  const std::string bypass_json = read_file(bypass_report);

  std::filesystem::remove(baseline_report);
  std::filesystem::remove(ai_report);
  std::filesystem::remove(bypass_report);

  if (!contains_all_keys(baseline_json) || !contains_all_keys(ai_json) || !contains_all_keys(bypass_json)) {
    std::cerr << "Benchmark JSON is missing required keys.\n";
    return EXIT_FAILURE;
  }

  if (!contains_marker(baseline_json, "\"pipeline_mode\": \"baseline\"") ||
      !contains_marker(baseline_json, "\"provider\": \"baseline\"") ||
      !contains_marker(baseline_json, "\"backend_kind\": \"baseline\"") ||
      !contains_marker(baseline_json, "\"present_mode\": \"processed\"") ||
      !contains_marker(baseline_json, "\"render_mode\": \"baseline\"") ||
      !contains_marker(baseline_json, "\"style_prompt_mode\": \"not_applicable\"") ||
      !contains_marker(baseline_json, "\"style_prompt_applied\": false") ||
      !contains_marker(baseline_json, "\"ai_active\": false")) {
    std::cerr << "Baseline benchmark markers missing.\nJSON:\n" << baseline_json << '\n';
    return EXIT_FAILURE;
  }

  if (!contains_marker(ai_json, "\"pipeline_mode\": \"ai\"") ||
      !contains_marker(ai_json, "\"provider\": \"cpu\"") ||
      !contains_marker(ai_json, "\"backend_kind\": \"diagnostic_remaster\"") ||
      !contains_marker(ai_json, "\"accelerator_device\": \"CPU\"") ||
      !contains_marker(ai_json, "\"artifact_kind\": \"procedural_filter\"") ||
      !contains_marker(ai_json, "\"present_mode\": \"processed\"") ||
      !contains_marker(ai_json, "\"model_id\": \"diagnostic-fixed-remaster-safe\"") ||
      !contains_marker(ai_json, "\"render_mode\": \"diagnostic_remaster\"") ||
      !contains_marker(ai_json, "\"style_prompt_mode\": \"recorded_only\"") ||
      !contains_marker(ai_json, "\"style_prompt_applied\": false") ||
      !contains_marker(ai_json, "\"ai_active\": true")) {
    std::cerr << "AI benchmark markers missing.\nJSON:\n" << ai_json << '\n';
    return EXIT_FAILURE;
  }

  if (!contains_marker(bypass_json, "\"pipeline_mode\": \"bypass\"") ||
      !contains_marker(bypass_json, "\"provider\": \"bypass\"") ||
      !contains_marker(bypass_json, "\"backend_kind\": \"bypass\"") ||
      !contains_marker(bypass_json, "\"present_mode\": \"processed\"") ||
      !contains_marker(bypass_json, "\"render_mode\": \"bypass\"") ||
      !contains_marker(bypass_json, "\"style_prompt_mode\": \"not_applicable\"") ||
      !contains_marker(bypass_json, "\"style_prompt_applied\": false") ||
      !contains_marker(bypass_json, "\"fallback_reason\": \"forced_bypass\"") ||
      !contains_marker(bypass_json, "\"ai_active\": false")) {
    std::cerr << "Bypass benchmark markers missing.\nJSON:\n" << bypass_json << '\n';
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
