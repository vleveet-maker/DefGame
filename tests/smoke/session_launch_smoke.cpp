#include <windows.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr const char* kJsonKeys[] = {
  "session_started",
  "game_pid",
  "runtime_pid",
  "session_file",
  "launched_game_id",
  "launched_quality_tier",
  "present_mode",
  "style_prompt",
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

bool contains_true_flag(const std::string& json, const std::string& key) {
  return json.find("\"" + key + "\": true") != std::string::npos;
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
         << "capture_source=desktop\n"
         << "preferred_backend=auto\n"
         << "default_profile=balanced\n";
  return stream.good();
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
  const auto fake_game_path = exe_dir / "fake_game_fixture.exe";
  const auto report_path =
    exe_dir / ("phase2-session-launch-" + std::to_string(GetCurrentProcessId()) + ".json");
  const auto catalog_path =
    exe_dir / ("phase2-session-catalog-" + std::to_string(GetCurrentProcessId()) + ".ini");
  const auto ready_file =
    exe_dir / ("phase2-fake-game-ready-" + std::to_string(GetCurrentProcessId()) + ".txt");

  std::filesystem::remove(report_path);
  std::filesystem::remove(catalog_path);
  std::filesystem::remove(ready_file);

  if (!write_catalog(catalog_path, fake_game_path, ready_file, exe_dir)) {
    std::cerr << "Failed to write temporary catalog.\n";
    CloseHandle(write_pipe);
    CloseHandle(read_pipe);
    return EXIT_FAILURE;
  }

  std::wstring command =
    quote_argument(launcher_path.wstring()) +
    L" --catalog-file " + quote_argument(catalog_path.wstring()) +
    L" --auto-start fake-game --adapter-index 0 --style-prompt " + quote_argument(L"grim remaster") +
    L" --session-report " + quote_argument(report_path.wstring());

  STARTUPINFOW startup_info{};
  startup_info.cb = sizeof(startup_info);
  startup_info.dwFlags = STARTF_USESTDHANDLES;
  startup_info.hStdOutput = write_pipe;
  startup_info.hStdError = write_pipe;

  PROCESS_INFORMATION process_info{};
  command.push_back(L'\0');

  const BOOL created = CreateProcessW(
    launcher_path.c_str(),
    command.data(),
    nullptr,
    nullptr,
    TRUE,
    CREATE_NO_WINDOW,
    nullptr,
    exe_dir.c_str(),
    &startup_info,
    &process_info);

  CloseHandle(write_pipe);

  if (!created) {
    std::cerr << "CreateProcess failed for " << launcher_path << '\n';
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

  if (!std::filesystem::exists(report_path)) {
    std::cerr << "Session report was not created.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  const std::string json = read_file(report_path);

  if (!contains_all_keys(json)) {
    std::cerr << "Session report is missing required keys.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  if (!contains_true_flag(json, "session_started")) {
    std::cerr << "Session did not report success.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  if (extract_json_string(json, "launched_game_id") != "fake-game") {
    std::cerr << "Unexpected launched_game_id.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  if (extract_json_string(json, "style_prompt") != "grim remaster") {
    std::cerr << "Unexpected style_prompt.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  if (extract_json_string(json, "present_mode") != "compare-vertical") {
    std::cerr << "Unexpected present_mode.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  const auto session_file = extract_json_string(json, "session_file");
  if (session_file.empty() || !std::filesystem::exists(std::filesystem::path(session_file))) {
    std::cerr << "Session file was not created.\nJSON:\n" << json << '\n';
    return EXIT_FAILURE;
  }

  const std::string session_json = read_file(std::filesystem::path(session_file));
  if (session_json.find("\"present_mode\": \"compare-vertical\"") == std::string::npos) {
    std::cerr << "Active session JSON is missing compare mode.\nJSON:\n" << session_json << '\n';
    return EXIT_FAILURE;
  }

  std::filesystem::remove(report_path);
  std::filesystem::remove(catalog_path);
  std::filesystem::remove(ready_file);
  return EXIT_SUCCESS;
}
