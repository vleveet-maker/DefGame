#include "session/session_orchestrator.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <string>

#include <windows.h>

namespace defgame::session {

namespace {

std::string to_utf8(std::wstring_view value) {
  if (value.empty()) {
    return {};
  }

  const int required = WideCharToMultiByte(
    CP_UTF8,
    0,
    value.data(),
    static_cast<int>(value.size()),
    nullptr,
    0,
    nullptr,
    nullptr);
  if (required <= 0) {
    return {};
  }

  std::string output(static_cast<std::size_t>(required), '\0');
  WideCharToMultiByte(
    CP_UTF8,
    0,
    value.data(),
    static_cast<int>(value.size()),
    output.data(),
    required,
    nullptr,
    nullptr);
  return output;
}

std::string escape_json(const std::string& value) {
  std::string escaped;
  escaped.reserve(value.size());
  for (const char character : value) {
    switch (character) {
      case '\\':
        escaped += "\\\\";
        break;
      case '"':
        escaped += "\\\"";
        break;
      case '\n':
        escaped += "\\n";
        break;
      case '\r':
        escaped += "\\r";
        break;
      case '\t':
        escaped += "\\t";
        break;
      default:
        escaped += character;
        break;
    }
  }
  return escaped;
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

std::wstring default_working_directory(const SessionLaunchRequest& request) {
  if (!request.working_dir.empty()) {
    return request.working_dir;
  }
  return std::filesystem::path(request.exe_path).parent_path().wstring();
}

std::wstring absolutize_path(std::wstring value) {
  if (value.empty()) {
    return value;
  }
  return std::filesystem::absolute(std::filesystem::path(std::move(value))).wstring();
}

std::filesystem::path active_session_path_for(std::wstring_view runtime_exe_path) {
  const std::filesystem::path runtime_path = std::filesystem::absolute(std::filesystem::path(std::wstring(runtime_exe_path)));
  return runtime_path.parent_path().parent_path() / "session" / "active-session.json";
}

std::filesystem::path find_project_config_path(
  const std::filesystem::path& runtime_path,
  std::wstring_view filename) {
  auto current = runtime_path.parent_path();
  while (!current.empty()) {
    const auto candidate = current / "config" / std::wstring(filename);
    if (std::filesystem::exists(candidate)) {
      return candidate;
    }

    const auto parent = current.parent_path();
    if (parent == current) {
      break;
    }
    current = parent;
  }

  return std::filesystem::current_path() / "config" / std::wstring(filename);
}

std::filesystem::path inference_config_path_for(std::wstring_view runtime_exe_path) {
  const std::filesystem::path runtime_path = std::filesystem::absolute(std::filesystem::path(std::wstring(runtime_exe_path)));
  return find_project_config_path(runtime_path, L"inference_profiles.ini");
}

std::filesystem::path accelerator_config_path_for(std::wstring_view runtime_exe_path) {
  const std::filesystem::path runtime_path = std::filesystem::absolute(std::filesystem::path(std::wstring(runtime_exe_path)));
  return find_project_config_path(runtime_path, L"accelerator_backends.ini");
}

std::filesystem::path default_runtime_report_path_for(std::wstring_view runtime_exe_path, std::wstring_view game_id) {
  const std::filesystem::path runtime_path = std::filesystem::absolute(std::filesystem::path(std::wstring(runtime_exe_path)));
  const std::wstring report_stem = std::wstring(game_id).empty() ? L"runtime-session" : std::wstring(game_id);
  return runtime_path.parent_path().parent_path() / "reports" / (report_stem + L"-runtime.json");
}

std::wstring build_game_command_line(const SessionLaunchRequest& request) {
  std::wstring command_line = quote_argument(request.exe_path);
  if (!request.launch_args.empty()) {
    command_line += L" ";
    command_line += request.launch_args;
  }
  return command_line;
}

std::wstring build_runtime_command_line(
  std::wstring_view runtime_exe_path,
  std::wstring_view session_file_path,
  const SessionLaunchRequest& request,
  std::uint32_t capture_target_pid) {
  const std::wstring inference_config_path =
    (request.inference_config_path.empty() ? inference_config_path_for(runtime_exe_path).wstring()
                                           : request.inference_config_path);
  const std::wstring accelerator_config_path =
    (request.accelerator_config_path.empty() ? accelerator_config_path_for(runtime_exe_path).wstring()
                                             : request.accelerator_config_path);
  const std::wstring runtime_report_path =
    request.runtime_report_path.empty() ? default_runtime_report_path_for(runtime_exe_path, request.game_id).wstring()
                                        : request.runtime_report_path;
  std::wstring command_line = quote_argument(runtime_exe_path);
  command_line += L" --source ";
  command_line += quote_argument(request.capture_source.empty() ? L"desktop" : request.capture_source);
  if (capture_target_pid != 0U) {
    command_line += L" --capture-target-pid ";
    command_line += quote_argument(std::to_wstring(capture_target_pid));
  }
  command_line += L" --backend ";
  command_line += quote_argument(request.backend.empty() ? L"auto" : request.backend);
  command_line += L" --duration-ms ";
  command_line += quote_argument(std::to_wstring(request.runtime_duration_ms));
  command_line += L" --metrics-overlay on";
  command_line += L" --pipeline ";
  command_line += quote_argument(request.effective_pipeline_mode.empty() ? L"baseline" : request.effective_pipeline_mode);
  command_line += L" --provider ";
  command_line += quote_argument(request.effective_provider.empty() ? L"auto" : request.effective_provider);
  command_line += L" --present-mode ";
  command_line += quote_argument(request.present_mode.empty() ? L"processed" : request.present_mode);
  command_line += L" --inference-config ";
  command_line += quote_argument(inference_config_path);
  command_line += L" --accelerator-config ";
  command_line += quote_argument(accelerator_config_path);
  command_line += L" --report-json ";
  command_line += quote_argument(runtime_report_path);
  command_line += L" --session-file ";
  command_line += quote_argument(session_file_path);
  command_line += L" --game-id ";
  command_line += quote_argument(request.game_id);
  command_line += L" --profile-tier ";
  command_line += quote_argument(
    request.effective_profile_tier.empty() ? request.gpu_quality_tier : request.effective_profile_tier);
  command_line += L" --execution-lane ";
  command_line += quote_argument(request.gpu_execution_lane);
  command_line += L" --game-pace ";
  command_line += quote_argument(request.game_pace_class);
  command_line += L" --override-mode ";
  command_line += quote_argument(request.override_mode.empty() ? L"auto" : request.override_mode);
  command_line += L" --adaptive-reason ";
  command_line += quote_argument(request.adaptive_reason);
  command_line += L" --adaptive-source ";
  command_line += quote_argument(request.adaptive_source.empty() ? L"launcher-resolver" : request.adaptive_source);
  command_line += L" --allow-runtime-downgrade ";
  command_line += quote_argument(request.allow_runtime_downgrade ? L"on" : L"off");
  command_line += L" --target-min-fps ";
  command_line += quote_argument(std::to_wstring(request.adaptive_target_min_fps));
  command_line += L" --max-latency-ms ";
  command_line += quote_argument(std::to_wstring(request.adaptive_max_latency_ms));
  command_line += L" --style-prompt ";
  command_line += quote_argument(request.style_prompt);
  return command_line;
}

bool launch_process(
  const std::wstring& application_path,
  std::wstring command_line,
  const std::wstring& working_directory,
  PROCESS_INFORMATION& process_information) {
  STARTUPINFOW startup_info{};
  startup_info.cb = sizeof(startup_info);

  command_line.push_back(L'\0');
  ZeroMemory(&process_information, sizeof(process_information));

  return CreateProcessW(
           application_path.c_str(),
           command_line.data(),
           nullptr,
           nullptr,
           FALSE,
           0,
           nullptr,
           working_directory.empty() ? nullptr : working_directory.c_str(),
           &startup_info,
           &process_information) == TRUE;
}

}  // namespace

SessionOrchestrator::SessionOrchestrator() = default;

SessionOrchestrator::~SessionOrchestrator() {
  if (job_handle_ != nullptr) {
    CloseHandle(job_handle_);
    job_handle_ = nullptr;
  }
}

bool SessionOrchestrator::Launch(
  const SessionLaunchRequest& request,
  std::wstring_view runtime_exe_path,
  std::wstring_view session_report_path) {
  last_result_ = {};
  last_result_.session_file = active_session_path_for(runtime_exe_path).wstring();
  last_result_.launched_game_id = request.game_id;
  last_result_.launched_quality_tier = request.gpu_quality_tier;
  last_result_.effective_pipeline_mode = request.effective_pipeline_mode;
  last_result_.effective_provider = request.effective_provider;
  last_result_.effective_profile_tier = request.effective_profile_tier;
  last_result_.present_mode = request.present_mode;
  last_result_.capture_source = request.capture_source.empty() ? L"desktop" : request.capture_source;
  last_result_.compatibility_profile_id = request.compatibility_profile_id;
  last_result_.support_tier = request.support_tier;
  last_result_.validation_lane = request.validation_lane;
  last_result_.wrapper_hint = request.wrapper_hint;
  last_result_.notes_slug = request.notes_slug;
  last_result_.compatibility_evidence_path = request.compatibility_evidence_path;
  last_result_.override_mode = request.override_mode;
  last_result_.adaptive_reason = request.adaptive_reason;
  last_result_.style_prompt = request.style_prompt;
  last_result_.failure_reason.clear();

  if (!ensure_job_object()) {
    last_result_.failure_reason = L"job_object_unavailable";
    (void)write_session_report(session_report_path);
    return false;
  }

  PROCESS_INFORMATION game_process{};
  const std::wstring game_working_directory = default_working_directory(request);
  if (!launch_process(request.exe_path, build_game_command_line(request), game_working_directory, game_process)) {
    last_result_.failure_reason = L"game_launch_failed";
    (void)write_session_report(session_report_path);
    return false;
  }

  if (!assign_to_job(game_process.hProcess)) {
    last_result_.failure_reason = L"game_assign_job_failed";
    TerminateProcess(game_process.hProcess, EXIT_FAILURE);
    CloseHandle(game_process.hThread);
    CloseHandle(game_process.hProcess);
    (void)write_session_report(session_report_path);
    return false;
  }

  last_result_.game_pid = game_process.dwProcessId;
  last_result_.capture_target_pid =
    last_result_.capture_source == L"game-window" ? game_process.dwProcessId : 0U;
  CloseHandle(game_process.hThread);

  SessionLaunchRequest runtime_request = request;
  runtime_request.capture_target_pid = last_result_.capture_target_pid;
  if (runtime_request.inference_config_path.empty()) {
    runtime_request.inference_config_path = inference_config_path_for(runtime_exe_path).wstring();
  } else {
    runtime_request.inference_config_path = absolutize_path(std::move(runtime_request.inference_config_path));
  }
  if (runtime_request.accelerator_config_path.empty()) {
    runtime_request.accelerator_config_path = accelerator_config_path_for(runtime_exe_path).wstring();
  } else {
    runtime_request.accelerator_config_path = absolutize_path(std::move(runtime_request.accelerator_config_path));
  }
  if (runtime_request.runtime_report_path.empty()) {
    runtime_request.runtime_report_path =
      default_runtime_report_path_for(runtime_exe_path, runtime_request.game_id).wstring();
  } else {
    runtime_request.runtime_report_path = absolutize_path(std::move(runtime_request.runtime_report_path));
  }
  (void)WriteActiveSessionJson(runtime_request, last_result_.session_file);

  PROCESS_INFORMATION runtime_process{};
  const std::wstring runtime_path(runtime_exe_path);
  const std::wstring runtime_working_directory = std::filesystem::path(runtime_path).parent_path().wstring();
  if (!launch_process(
        runtime_path,
        build_runtime_command_line(
          runtime_path,
          last_result_.session_file,
          runtime_request,
          last_result_.capture_target_pid),
        runtime_working_directory,
        runtime_process)) {
    last_result_.failure_reason = L"runtime_launch_failed";
    TerminateProcess(game_process.hProcess, EXIT_FAILURE);
    CloseHandle(game_process.hProcess);
    (void)write_session_report(session_report_path);
    return false;
  }

  if (!assign_to_job(runtime_process.hProcess)) {
    last_result_.failure_reason = L"runtime_assign_job_failed";
    TerminateProcess(runtime_process.hProcess, EXIT_FAILURE);
    TerminateProcess(game_process.hProcess, EXIT_FAILURE);
    CloseHandle(runtime_process.hThread);
    CloseHandle(runtime_process.hProcess);
    CloseHandle(game_process.hProcess);
    (void)write_session_report(session_report_path);
    return false;
  }

  last_result_.runtime_pid = runtime_process.dwProcessId;
  last_result_.session_started = true;

  CloseHandle(runtime_process.hThread);
  CloseHandle(runtime_process.hProcess);
  CloseHandle(game_process.hProcess);

  (void)write_session_report(session_report_path);
  return true;
}

const SessionLaunchResult& SessionOrchestrator::last_result() const {
  return last_result_;
}

bool SessionOrchestrator::ensure_job_object() {
  if (job_handle_ != nullptr) {
    return true;
  }

  job_handle_ = CreateJobObjectW(nullptr, nullptr);
  if (job_handle_ == nullptr) {
    return false;
  }

  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  if (!SetInformationJobObject(
        job_handle_,
        JobObjectExtendedLimitInformation,
        &limits,
        sizeof(limits))) {
    CloseHandle(job_handle_);
    job_handle_ = nullptr;
    return false;
  }

  return true;
}

bool SessionOrchestrator::assign_to_job(HANDLE process_handle) const {
  return job_handle_ != nullptr && AssignProcessToJobObject(job_handle_, process_handle) == TRUE;
}

bool SessionOrchestrator::write_session_report(std::wstring_view session_report_path) const {
  if (session_report_path.empty()) {
    return true;
  }

  const std::filesystem::path output_path{std::wstring(session_report_path)};
  if (output_path.has_parent_path()) {
    std::filesystem::create_directories(output_path.parent_path());
  }

  std::ofstream stream(output_path, std::ios::trunc);
  if (!stream.is_open()) {
    return false;
  }

  stream << std::fixed << std::setprecision(2);
  stream << "{\n"
         << "  \"session_started\": " << (last_result_.session_started ? "true" : "false") << ",\n"
         << "  \"game_pid\": " << last_result_.game_pid << ",\n"
         << "  \"runtime_pid\": " << last_result_.runtime_pid << ",\n"
         << "  \"session_file\": \"" << escape_json(to_utf8(last_result_.session_file)) << "\",\n"
         << "  \"launched_game_id\": \"" << escape_json(to_utf8(last_result_.launched_game_id)) << "\",\n"
         << "  \"launched_quality_tier\": \""
         << escape_json(to_utf8(last_result_.launched_quality_tier)) << "\",\n"
         << "  \"effective_pipeline_mode\": \""
         << escape_json(to_utf8(last_result_.effective_pipeline_mode)) << "\",\n"
         << "  \"effective_provider\": \"" << escape_json(to_utf8(last_result_.effective_provider)) << "\",\n"
         << "  \"effective_profile_tier\": \""
         << escape_json(to_utf8(last_result_.effective_profile_tier)) << "\",\n"
         << "  \"present_mode\": \"" << escape_json(to_utf8(last_result_.present_mode)) << "\",\n"
         << "  \"capture_source\": \"" << escape_json(to_utf8(last_result_.capture_source)) << "\",\n"
         << "  \"capture_target_pid\": " << last_result_.capture_target_pid << ",\n"
         << "  \"compatibility_profile_id\": \""
         << escape_json(to_utf8(last_result_.compatibility_profile_id)) << "\",\n"
         << "  \"support_tier\": \"" << escape_json(to_utf8(last_result_.support_tier)) << "\",\n"
         << "  \"validation_lane\": \"" << escape_json(to_utf8(last_result_.validation_lane)) << "\",\n"
         << "  \"wrapper_hint\": \"" << escape_json(to_utf8(last_result_.wrapper_hint)) << "\",\n"
         << "  \"notes_slug\": \"" << escape_json(to_utf8(last_result_.notes_slug)) << "\",\n"
         << "  \"compatibility_evidence_path\": \""
         << escape_json(to_utf8(last_result_.compatibility_evidence_path)) << "\",\n"
         << "  \"override_mode\": \"" << escape_json(to_utf8(last_result_.override_mode)) << "\",\n"
         << "  \"adaptive_reason\": \"" << escape_json(to_utf8(last_result_.adaptive_reason)) << "\",\n"
         << "  \"style_prompt\": \"" << escape_json(to_utf8(last_result_.style_prompt)) << "\",\n"
         << "  \"failure_reason\": \"" << escape_json(to_utf8(last_result_.failure_reason)) << "\"\n"
         << "}\n";
  return stream.good();
}

}  // namespace defgame::session
