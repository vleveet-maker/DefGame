#include <windows.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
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

bool wait_for_file(const std::filesystem::path& path, std::chrono::milliseconds timeout) {
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < deadline) {
    if (std::filesystem::exists(path)) {
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  return std::filesystem::exists(path);
}

bool launch_fixture(
  const std::filesystem::path& fixture_path,
  const std::filesystem::path& working_directory,
  const std::filesystem::path& ready_file,
  PROCESS_INFORMATION& process_info) {
  STARTUPINFOW startup_info{};
  startup_info.cb = sizeof(startup_info);

  std::wstring command = quote_argument(fixture_path.wstring()) + L" --ready-file " + quote_argument(ready_file.wstring());
  std::vector<wchar_t> mutable_command(command.begin(), command.end());
  mutable_command.push_back(L'\0');

  return CreateProcessW(
           fixture_path.wstring().c_str(),
           mutable_command.data(),
           nullptr,
           nullptr,
           FALSE,
           0,
           nullptr,
           working_directory.wstring().c_str(),
           &startup_info,
           &process_info) == TRUE;
}

bool run_benchmark(const std::filesystem::path& benchmark_path, const std::wstring& command, std::string& output) {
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

  std::vector<wchar_t> mutable_command(command.begin(), command.end());
  mutable_command.push_back(L'\0');

  PROCESS_INFORMATION process_info{};
  const BOOL created = CreateProcessW(
    benchmark_path.wstring().c_str(),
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
  const auto fixture_path = exe_dir / "fake_window_game_fixture.exe";
  const auto benchmark_path = exe_dir / "defgame_benchmark.exe";
  const auto inference_fixture = exe_dir.parent_path().parent_path() / "tests" / "fixtures" / "inference_profiles.ini";
  const auto accelerator_fixture =
    exe_dir.parent_path().parent_path() / "tests" / "fixtures" / "accelerator_backends.ini";
  const auto ready_file = exe_dir / ("window-capture-ready-" + std::to_string(GetCurrentProcessId()) + ".txt");
  const auto report_path = exe_dir / ("window-capture-report-" + std::to_string(GetCurrentProcessId()) + ".json");

  std::filesystem::remove(ready_file);
  std::filesystem::remove(report_path);

  PROCESS_INFORMATION fixture_process{};
  if (!launch_fixture(fixture_path, exe_dir, ready_file, fixture_process)) {
    std::cerr << "Failed to launch fake window fixture.\n";
    return EXIT_FAILURE;
  }

  const auto cleanup = [&]() {
    if (fixture_process.hProcess != nullptr) {
      WaitForSingleObject(fixture_process.hProcess, 100);
      DWORD exit_code = 0;
      GetExitCodeProcess(fixture_process.hProcess, &exit_code);
      if (exit_code == STILL_ACTIVE) {
        TerminateProcess(fixture_process.hProcess, EXIT_FAILURE);
      }
      CloseHandle(fixture_process.hThread);
      CloseHandle(fixture_process.hProcess);
      fixture_process = {};
    }
    std::filesystem::remove(ready_file);
    std::filesystem::remove(report_path);
  };

  if (!wait_for_file(ready_file, std::chrono::milliseconds(5000))) {
    std::cerr << "Fake window fixture never became ready.\n";
    cleanup();
    return EXIT_FAILURE;
  }

  std::wstring command =
    quote_argument(benchmark_path.wstring()) +
    L" --source game-window --capture-target-pid " + std::to_wstring(fixture_process.dwProcessId) +
    L" --backend auto --frames 30 --warmup-frames 5 --report-json " + quote_argument(report_path.wstring()) +
    L" --pipeline ai --provider cpu --profile-tier safe --present-mode compare-vertical --style-prompt " +
    quote_argument(L"window capture compare smoke") +
    L" --inference-config " + quote_argument(inference_fixture.wstring()) +
    L" --accelerator-config " + quote_argument(accelerator_fixture.wstring());

  std::string output;
  if (!run_benchmark(benchmark_path, command, output)) {
    std::cerr << "Window capture benchmark failed.\nOutput:\n" << output << '\n';
    cleanup();
    return EXIT_FAILURE;
  }

  if (!std::filesystem::exists(report_path)) {
    std::cerr << "Window capture benchmark report was not created.\nOutput:\n" << output << '\n';
    cleanup();
    return EXIT_FAILURE;
  }

  const std::string report_json = read_file(report_path);
  if (!contains_marker(output, "backend_selected=window") ||
      !contains_marker(output, "present_mode=compare-vertical") ||
      !contains_marker(report_json, "\"backend\": \"window\"") ||
      !contains_marker(report_json, "\"source\": \"game-window\"") ||
      !contains_marker(report_json, "\"capture_target_pid\": " + std::to_string(fixture_process.dwProcessId)) ||
      !contains_marker(report_json, "\"present_mode\": \"compare-vertical\"") ||
      !contains_marker(report_json, "\"backend_kind\": \"diagnostic_remaster\"") ||
      !contains_marker(report_json, "\"render_mode\": \"diagnostic_remaster\"") ||
      !contains_marker(report_json, "\"ai_active\": true")) {
    std::cerr << "Window capture markers missing.\nOutput:\n" << output << "\nJSON:\n" << report_json << '\n';
    cleanup();
    return EXIT_FAILURE;
  }

  cleanup();
  return EXIT_SUCCESS;
}
