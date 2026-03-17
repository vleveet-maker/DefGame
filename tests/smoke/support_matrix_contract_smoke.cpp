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

bool run_generator(
  const std::filesystem::path& generator_path,
  const std::wstring& command,
  const std::filesystem::path& working_directory,
  DWORD& exit_code) {
  STARTUPINFOW startup_info{};
  startup_info.cb = sizeof(startup_info);

  std::vector<wchar_t> mutable_command(command.begin(), command.end());
  mutable_command.push_back(L'\0');

  PROCESS_INFORMATION process_info{};
  const BOOL created = CreateProcessW(
    generator_path.wstring().c_str(),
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
  const auto generator_path = exe_dir / "defgame_support_matrix.exe";
  const auto output_path = exe_dir / ("phase5-support-matrix-" + std::to_string(GetCurrentProcessId()) + ".md");
  const auto games_config = exe_dir.parent_path().parent_path() / "config" / "games.ini";
  const auto compatibility_config = exe_dir.parent_path().parent_path() / "config" / "compatibility_profiles.ini";

  std::filesystem::remove(output_path);

  const std::wstring command =
    quote_argument(generator_path.wstring()) +
    L" --games-config " + quote_argument(games_config.wstring()) +
    L" --compat-config " + quote_argument(compatibility_config.wstring()) +
    L" --output " + quote_argument(output_path.wstring());

  DWORD exit_code = 0;
  if (!run_generator(generator_path, command, exe_dir, exit_code) || exit_code != EXIT_SUCCESS) {
    std::cerr << "defgame_support_matrix failed with exit code " << exit_code << ".\n";
    return EXIT_FAILURE;
  }

  const std::string markdown = read_file(output_path);
  if (!contains_marker(markdown, "| Game | Support Tier | Validation Lane | Preferred Pipeline | Preferred Profile | Wrapper Hint | Current Status |") ||
      !contains_marker(markdown, "TimeShift") ||
      !contains_marker(markdown, "Icewind Dale II") ||
      !contains_marker(markdown, "Might and Magic VII") ||
      !contains_marker(markdown, "Heroes IV") ||
      !contains_marker(markdown, "diagnostic-only") ||
      !contains_marker(markdown, "functional-candidate") ||
      !contains_marker(markdown, "RTX validation pending")) {
    std::cerr << "Support matrix output is missing required markers.\nMarkdown:\n" << markdown << '\n';
    return EXIT_FAILURE;
  }

  std::filesystem::remove(output_path);
  return EXIT_SUCCESS;
}
