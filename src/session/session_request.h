#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace defgame::session {

struct SessionLaunchRequest {
  std::wstring game_id;
  std::wstring game_title;
  std::wstring exe_path;
  std::wstring working_dir;
  std::wstring launch_args;
  std::wstring gpu_display_name;
  std::wstring gpu_quality_tier;
  std::wstring gpu_execution_lane;
  std::wstring game_pace_class;
  std::wstring override_mode;
  std::wstring effective_pipeline_mode;
  std::wstring effective_provider;
  std::wstring effective_profile_tier;
  std::wstring present_mode;
  std::wstring compatibility_profile_id;
  std::wstring support_tier;
  std::wstring validation_lane;
  std::wstring wrapper_hint;
  std::wstring notes_slug;
  std::wstring compatibility_evidence_path;
  std::wstring adaptive_reason;
  std::wstring adaptive_source;
  bool allow_runtime_downgrade{false};
  double adaptive_target_min_fps{0.0};
  double adaptive_max_latency_ms{0.0};
  std::wstring style_prompt;
  std::wstring capture_source;
  std::uint32_t capture_target_pid{0};
  std::wstring backend;
  std::wstring inference_config_path;
  std::wstring accelerator_config_path;
  std::wstring runtime_report_path;
  std::uint32_t runtime_duration_ms{0};
};

bool WriteActiveSessionJson(const SessionLaunchRequest& request, std::wstring_view output_path);

}  // namespace defgame::session
