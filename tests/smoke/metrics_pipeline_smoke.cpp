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
};

std::filesystem::path current_directory() {
  std::vector<char> buffer(MAX_PATH);
  DWORD length = GetModuleFileNameA(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  return std::filesystem::path(std::string(buffer.data(), length)).parent_path();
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

bool has_non_zero_frame_count(const std::string& json) {
  const auto key_pos = json.find("\"frame_count\"");
  if (key_pos == std::string::npos) {
    return false;
  }

  const auto value_pos = json.find_first_of("0123456789", key_pos);
  if (value_pos == std::string::npos) {
    return false;
  }

  return json[value_pos] != '0';
}

}  // namespace

int main() {
  SECURITY_ATTRIBUTES attrs{};
  attrs.nLength = sizeof(attrs);
  attrs.bInheritHandle = TRUE;

  HANDLE read_pipe = nullptr;
  HANDLE write_pipe = nullptr;
  if (!CreatePipe(&read_pipe, &write_pipe, &attrs, 0)) {
    std::cerr << "CreatePipe failed\n";
    return EXIT_FAILURE;
  }

  SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);

  const auto exe_dir = current_directory();
  const auto benchmark_path = exe_dir / "defgame_benchmark.exe";
  const auto report_path =
    exe_dir / ("metrics-pipeline-smoke-" + std::to_string(GetCurrentProcessId()) + ".json");
  std::filesystem::remove(report_path);

  std::ostringstream command;
  command << '"' << benchmark_path.string() << '"'
          << " --source test-window --backend auto --frames 120 --warmup-frames 10 --report-json "
          << '"' << report_path.string() << '"';
  std::string command_string = command.str();

  STARTUPINFOA startup_info{};
  startup_info.cb = sizeof(startup_info);
  startup_info.dwFlags = STARTF_USESTDHANDLES;
  startup_info.hStdOutput = write_pipe;
  startup_info.hStdError = write_pipe;

  PROCESS_INFORMATION process_info{};
  std::vector<char> mutable_command(command_string.begin(), command_string.end());
  mutable_command.push_back('\0');

  const BOOL created = CreateProcessA(
    benchmark_path.string().c_str(),
    mutable_command.data(),
    nullptr,
    nullptr,
    TRUE,
    CREATE_NO_WINDOW,
    nullptr,
    exe_dir.string().c_str(),
    &startup_info,
    &process_info);

  CloseHandle(write_pipe);

  if (!created) {
    std::cerr << "CreateProcess failed for " << benchmark_path << '\n';
    CloseHandle(read_pipe);
    return EXIT_FAILURE;
  }

  WaitForSingleObject(process_info.hProcess, INFINITE);
  DWORD exit_code = 0;
  GetExitCodeProcess(process_info.hProcess, &exit_code);

  const std::string output = read_all(read_pipe);

  CloseHandle(process_info.hThread);
  CloseHandle(process_info.hProcess);
  CloseHandle(read_pipe);

  if (exit_code != EXIT_SUCCESS) {
    std::cerr << "defgame_benchmark exited with " << exit_code << "\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  if (!std::filesystem::exists(report_path)) {
    std::cerr << "Benchmark report was not created.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  const std::string json = read_file(report_path);
  std::filesystem::remove(report_path);

  if (!contains_all_keys(json)) {
    std::cerr << "Benchmark report is missing required keys.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  if (!has_non_zero_frame_count(json)) {
    std::cerr << "Benchmark report has zero frame_count.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
