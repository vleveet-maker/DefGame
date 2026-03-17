#pragma once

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
  std::wstring style_prompt;
  std::wstring capture_source;
  std::wstring backend;
};

bool WriteActiveSessionJson(const SessionLaunchRequest& request, std::wstring_view output_path);

}  // namespace defgame::session
