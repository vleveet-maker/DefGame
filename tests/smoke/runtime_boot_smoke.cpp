#include <windows.h>

#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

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

bool contains_runtime_ready(const std::string& output) {
  return output.find("runtime_ready") != std::string::npos;
}

bool contains_backend_selected(const std::string& output) {
  return output.find("backend_selected=") != std::string::npos;
}

bool contains_present_loop_frames(const std::string& output) {
  return output.find("present_loop_frames=") != std::string::npos;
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

  const auto app_path = current_directory() / "defgame_app.exe";
  std::ostringstream command;
  command << '"' << app_path.string() << '"'
          << " --source test-window --backend auto --duration-ms 1500 --metrics-overlay off";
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
    app_path.string().c_str(),
    mutable_command.data(),
    nullptr,
    nullptr,
    TRUE,
    CREATE_NO_WINDOW,
    nullptr,
    current_directory().string().c_str(),
    &startup_info,
    &process_info);

  CloseHandle(write_pipe);

  if (!created) {
    std::cerr << "CreateProcess failed for " << app_path << '\n';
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
    std::cerr << "defgame_app exited with " << exit_code << "\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  if (!contains_runtime_ready(output)) {
    std::cerr << "Missing runtime_ready marker.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  if (!contains_backend_selected(output)) {
    std::cerr << "Missing backend_selected marker.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  if (!contains_present_loop_frames(output)) {
    std::cerr << "Missing present_loop_frames marker.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
