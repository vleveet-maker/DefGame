#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "session/session_request.h"

namespace defgame::session {

struct SessionLaunchResult {
  bool session_started{false};
  DWORD game_pid{0};
  DWORD runtime_pid{0};
  std::wstring session_file;
  std::wstring launched_game_id;
  std::wstring launched_quality_tier;
  std::wstring effective_pipeline_mode;
  std::wstring effective_provider;
  std::wstring effective_profile_tier;
  std::wstring present_mode;
  std::wstring capture_source;
  std::uint32_t capture_target_pid{0};
  std::wstring compatibility_profile_id;
  std::wstring support_tier;
  std::wstring validation_lane;
  std::wstring wrapper_hint;
  std::wstring notes_slug;
  std::wstring compatibility_evidence_path;
  std::wstring override_mode;
  std::wstring adaptive_reason;
  std::wstring style_prompt;
  std::wstring failure_reason;
};

class SessionOrchestrator {
public:
  SessionOrchestrator();
  ~SessionOrchestrator();

  SessionOrchestrator(const SessionOrchestrator&) = delete;
  SessionOrchestrator& operator=(const SessionOrchestrator&) = delete;

  bool Launch(
    const SessionLaunchRequest& request,
    std::wstring_view runtime_exe_path,
    std::wstring_view session_report_path);

  [[nodiscard]] const SessionLaunchResult& last_result() const;

private:
  [[nodiscard]] bool ensure_job_object();
  [[nodiscard]] bool assign_to_job(HANDLE process_handle) const;
  [[nodiscard]] bool write_session_report(std::wstring_view session_report_path) const;

  HANDLE job_handle_{nullptr};
  SessionLaunchResult last_result_{};
};

}  // namespace defgame::session
