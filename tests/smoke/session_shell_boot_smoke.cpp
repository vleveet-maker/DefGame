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
  "game_count",
  "adapter_count",
  "selected_game_id",
  "selected_quality_tier",
  "effective_present_mode",
  "effective_artifact_path",
  "effective_artifact_issue",
  "effective_artifact_ready",
  "prompt_allows_free_text",
  "start_enabled",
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

bool key_has_non_zero_value(const std::string& json, const std::string& key) {
  const auto key_pos = json.find(std::string{"\""} + key + '"');
  if (key_pos == std::string::npos) {
    return false;
  }

  const auto value_pos = json.find_first_of("0123456789", key_pos);
  if (value_pos == std::string::npos) {
    return false;
  }

  return json[value_pos] != '0';
}

bool contains_true(const std::string& json, const std::string& key) {
  return json.find(std::string{"\""} + key + "\": true") != std::string::npos;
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
  const auto launcher_path = exe_dir / "defgame_launcher.exe";
  const auto fixture_path = defgame::tests::FixtureRoot(exe_dir) / "session_catalog.ini";
  const auto dump_path =
    exe_dir / ("session-shell-boot-" + std::to_string(GetCurrentProcessId()) + ".json");
  std::filesystem::remove(dump_path);

  std::wostringstream command;
  command << L'"' << launcher_path.wstring() << L'"'
          << L" --catalog-file "
          << L'"' << fixture_path.wstring() << L'"'
          << L" --smoke-dump-state "
          << L'"' << dump_path.wstring() << L'"';
  std::wstring command_string = command.str();

  STARTUPINFOW startup_info{};
  startup_info.cb = sizeof(startup_info);
  startup_info.dwFlags = STARTF_USESTDHANDLES;
  startup_info.hStdOutput = write_pipe;
  startup_info.hStdError = write_pipe;

  PROCESS_INFORMATION process_info{};
  std::vector<wchar_t> mutable_command(command_string.begin(), command_string.end());
  mutable_command.push_back(L'\0');

  const BOOL created = CreateProcessW(
    launcher_path.wstring().c_str(),
    mutable_command.data(),
    nullptr,
    nullptr,
    TRUE,
    CREATE_NO_WINDOW,
    nullptr,
    exe_dir.wstring().c_str(),
    &startup_info,
    &process_info);

  CloseHandle(write_pipe);

  if (!created) {
    std::cerr << "CreateProcess failed for launcher\n";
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
    std::cerr << "defgame_launcher exited with " << exit_code << "\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  if (!std::filesystem::exists(dump_path)) {
    std::cerr << "Launcher smoke dump was not created.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  const std::string json = read_file(dump_path);
  std::filesystem::remove(dump_path);

  if (!contains_all_keys(json)) {
    std::cerr << "Launcher dump is missing required keys.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  if (!key_has_non_zero_value(json, "game_count")) {
    std::cerr << "Launcher dump has zero game_count.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  if (!key_has_non_zero_value(json, "adapter_count")) {
    std::cerr << "Launcher dump has zero adapter_count.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  if (!contains_true(json, "prompt_allows_free_text")) {
    std::cerr << "Launcher dump does not confirm free-text prompt input.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  if (json.find("\"effective_present_mode\": \"compare-vertical\"") == std::string::npos) {
    std::cerr << "Launcher dump does not persist compare-vertical mode.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
