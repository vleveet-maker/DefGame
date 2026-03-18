#pragma once

#include <chrono>
#include <string>

#include <windows.h>

#include "telemetry/frame_metrics.h"

namespace defgame::runtime::telemetry {

class MetricsOverlay {
public:
  explicit MetricsOverlay(std::wstring base_title);

  void setBaseTitle(std::wstring base_title);
  void maybeUpdate(HWND window_handle, const std::string& backend, const FrameMetricsSnapshot& snapshot);

private:
  std::wstring base_title_;
  std::chrono::steady_clock::time_point last_update_{};
};

}  // namespace defgame::runtime::telemetry
