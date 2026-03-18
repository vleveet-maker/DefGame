#include "telemetry/metrics_overlay.h"

#include <iomanip>
#include <sstream>

namespace defgame::runtime::telemetry {

namespace {

std::wstring widen(const std::string& value) {
  return std::wstring(value.begin(), value.end());
}

}  // namespace

MetricsOverlay::MetricsOverlay(std::wstring base_title) : base_title_(std::move(base_title)) {}

void MetricsOverlay::setBaseTitle(std::wstring base_title) {
  base_title_ = std::move(base_title);
}

void MetricsOverlay::maybeUpdate(HWND window_handle, const std::string& backend, const FrameMetricsSnapshot& snapshot) {
  const auto now = std::chrono::steady_clock::now();
  if (last_update_.time_since_epoch().count() != 0 &&
      std::chrono::duration_cast<std::chrono::milliseconds>(now - last_update_).count() < 1000) {
    return;
  }

  last_update_ = now;

  std::wostringstream title;
  title << base_title_
        << L" | backend=" << widen(backend)
        << L" | fps=" << std::fixed << std::setprecision(1) << snapshot.fps_avg
        << L" | latency=" << std::fixed << std::setprecision(1) << snapshot.latency_ms_avg << L"ms";
  SetWindowTextW(window_handle, title.str().c_str());
}

}  // namespace defgame::runtime::telemetry
