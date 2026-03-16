#pragma once

#include <cstdint>
#include <string>

#include <dxgi.h>

namespace defgame::runtime::telemetry {

struct FrameSample {
  std::uint64_t frame_id{0};
  std::int64_t capture_qpc{0};
  std::int64_t present_submit_qpc{0};
  std::uint64_t present_count{0};
  std::int64_t sync_qpc{0};
};

struct FrameMetricsSnapshot {
  double fps_avg{0.0};
  double fps_min{0.0};
  double frame_ms_avg{0.0};
  double frame_ms_p95{0.0};
  double latency_ms_avg{0.0};
  std::uint64_t frame_count{0};
  std::uint64_t present_count{0};
  std::string latency_mode{"qpc_only"};
};

class FrameMetricsCollector {
public:
  explicit FrameMetricsCollector(std::size_t window_size = 120);

  void recordCaptureStart(std::uint64_t frame_id);
  void recordPresentSubmit(std::uint64_t frame_id);
  void recordPresentStats(std::uint64_t present_count, std::int64_t sync_qpc);
  [[nodiscard]] FrameMetricsSnapshot snapshot() const;

private:
  std::size_t window_size_{120};
  std::int64_t qpc_frequency_{0};
  std::uint64_t last_present_count_{0};
};

void RecordPresentStatsFromSwapChain(IDXGISwapChain* swap_chain, FrameMetricsCollector& collector);

}  // namespace defgame::runtime::telemetry
