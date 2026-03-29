#include "test_paths.h"

#include <windows.h>

#include <filesystem>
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

std::string read_all(HANDLE handle) {
  std::string output;
  char chunk[512];
  DWORD bytes_read = 0;
  while (ReadFile(handle, chunk, sizeof(chunk), &bytes_read, nullptr) && bytes_read > 0) {
    output.append(chunk, chunk + bytes_read);
  }
  return output;
}

bool contains(const std::string& output, const std::string& marker) {
  return output.find(marker) != std::string::npos;
}

bool contains_any(const std::string& output, std::initializer_list<const char*> markers) {
  for (const auto* marker : markers) {
    if (contains(output, marker)) {
      return true;
    }
  }
  return false;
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

bool run_case(const std::filesystem::path& app_path, const std::string& arguments, std::string& output) {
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

  const std::wstring command_string = quote_argument(app_path.wstring()) + L" " + widen_ascii(arguments);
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
  const auto app_path = exe_dir / "defgame_app.exe";
  const auto fixture_root = defgame::tests::FixtureRoot(exe_dir);
  const auto fixture_path = fixture_root / "inference_profiles.ini";
  const auto accelerator_fixture = fixture_root / "accelerator_backends.ini";

  std::string output;
  std::ostringstream cpu_case;
  cpu_case << "--source test-window --backend auto --duration-ms 250 --metrics-overlay off "
           << "--pipeline ai --provider cpu --profile-tier safe --style-prompt \"grim remaster\" "
           << "--inference-config \"" << fixture_path.string() << "\" "
           << "--accelerator-config \"" << accelerator_fixture.string() << '"';
  if (!run_case(app_path, cpu_case.str(), output)) {
    std::cerr << "AI CPU case failed.\n";
    return EXIT_FAILURE;
  }
  if (!contains(output, "pipeline_mode=ai") ||
      !contains(output, "active_provider=cpu") ||
      !contains(output, "present_mode=processed") ||
      !contains(output, "model_id=diagnostic-fixed-remaster-safe") ||
      !contains(output, "backend_kind=diagnostic_remaster") ||
      !contains_any(output, {"accelerator_device=cpu", "accelerator_device=CPU"}) ||
      !contains(output, "artifact_kind=procedural_filter") ||
      !contains(output, "render_mode=diagnostic_remaster") ||
      !contains(output, "style_prompt_mode=recorded_only") ||
      !contains(output, "style_prompt_applied=false") ||
      !contains(output, "style_prompt_behavior=recorded_only") ||
      !contains(output, "ai_active=true")) {
    std::cerr << "AI CPU case missing markers.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  std::ostringstream trt_case;
  trt_case << "--source test-window --backend auto --duration-ms 250 --metrics-overlay off "
           << "--pipeline ai --provider tensorrt --profile-tier ultra --style-prompt \"grim remaster\" "
           << "--inference-config \"" << fixture_path.string() << "\" "
           << "--accelerator-config \"" << accelerator_fixture.string() << '"';
  if (!run_case(app_path, trt_case.str(), output)) {
    std::cerr << "TensorRT fallback case failed.\n";
    return EXIT_FAILURE;
  }
  if (!contains(output, "active_provider=bypass") ||
      !contains(output, "present_mode=processed") ||
      !contains(output, "render_mode=bypass") ||
      !contains(output, "fallback_reason=model_file_missing") ||
      !contains(output, "ai_active=false")) {
    std::cerr << "TensorRT fallback markers missing.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  std::ostringstream missing_case;
  missing_case << "--source test-window --backend auto --duration-ms 250 --metrics-overlay off "
               << "--pipeline ai --provider cpu --profile-tier balanced --style-prompt \"grim remaster\" "
               << "--inference-config \"" << fixture_path.string() << "\" "
               << "--accelerator-config \"" << accelerator_fixture.string() << '"';
  if (!run_case(app_path, missing_case.str(), output)) {
    std::cerr << "Missing model case failed.\n";
    return EXIT_FAILURE;
  }
  if (!contains(output, "active_provider=bypass") ||
      !contains(output, "present_mode=processed") ||
      !contains(output, "render_mode=bypass") ||
      !contains(output, "fallback_reason=model_file_missing") ||
      !contains(output, "ai_active=false")) {
    std::cerr << "Missing model markers missing.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  std::ostringstream pipeline_dir_case;
  pipeline_dir_case << "--source test-window --backend auto --duration-ms 250 --metrics-overlay off "
                    << "--pipeline ai --provider openvino --profile-tier high --style-prompt \"legacy fantasy remaster\" "
                    << "--inference-config \"" << fixture_path.string() << "\" "
                    << "--accelerator-config \"" << accelerator_fixture.string() << '"';
  if (!run_case(app_path, pipeline_dir_case.str(), output)) {
    std::cerr << "OpenVINO pipeline directory case failed.\n";
    return EXIT_FAILURE;
  }
  if (!contains(output, "active_provider=bypass") ||
      !contains(output, "present_mode=processed") ||
      !contains(output, "render_mode=bypass") ||
      !contains(output, "fallback_reason=pipeline_dir_missing") ||
      !contains(output, "ai_active=false")) {
    std::cerr << "OpenVINO pipeline directory markers missing.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  std::ostringstream bypass_case;
  bypass_case << "--source test-window --backend auto --duration-ms 250 --metrics-overlay off "
              << "--pipeline bypass --provider auto --profile-tier safe --style-prompt \"grim remaster\" "
              << "--inference-config \"" << fixture_path.string() << "\" "
              << "--accelerator-config \"" << accelerator_fixture.string() << '"';
  if (!run_case(app_path, bypass_case.str(), output)) {
    std::cerr << "Bypass case failed.\n";
    return EXIT_FAILURE;
  }
  if (!contains(output, "pipeline_mode=bypass") ||
      !contains(output, "active_provider=bypass") ||
      !contains(output, "present_mode=processed") ||
      !contains(output, "render_mode=bypass") ||
      !contains(output, "fallback_reason=forced_bypass") ||
      !contains(output, "ai_active=false")) {
    std::cerr << "Bypass markers missing.\nOutput:\n" << output << '\n';
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
