#include "telemetry/frame_metrics.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <numeric>
#include <unordered_map>
#include <vector>

namespace defgame::runtime::telemetry {

namespace {

struct CollectorState {
  std::deque<FrameSample> completed{};
  std::unordered_map<std::uint64_t, FrameSample> inflight{};
};

CollectorState& state_for(FrameMetricsCollector* collector) {
  static std::unordered_map<FrameMetricsCollector*, CollectorState> state;
  return state[collector];
}

double qpc_to_ms(std::int64_t delta, std::int64_t frequency) {
  if (frequency == 0) {
    return 0.0;
  }
  return (static_cast<double>(delta) * 1000.0) / static_cast<double>(frequency);
}

}  // namespace

FrameMetricsCollector::FrameMetricsCollector(std::size_t window_size) : window_size_(window_size) {
  LARGE_INTEGER frequency{};
  QueryPerformanceFrequency(&frequency);
  qpc_frequency_ = frequency.QuadPart;
}

void FrameMetricsCollector::recordCaptureStart(std::uint64_t frame_id) {
  LARGE_INTEGER now{};
  QueryPerformanceCounter(&now);

  auto& state = state_for(this);
  state.inflight[frame_id] = FrameSample{
    .frame_id = frame_id,
    .capture_qpc = now.QuadPart,
  };
}

void FrameMetricsCollector::recordPresentSubmit(std::uint64_t frame_id) {
  LARGE_INTEGER now{};
  QueryPerformanceCounter(&now);

  auto& state = state_for(this);
  auto it = state.inflight.find(frame_id);
  if (it == state.inflight.end()) {
    return;
  }

  it->second.present_submit_qpc = now.QuadPart;
  state.completed.push_back(it->second);
  state.inflight.erase(it);

  while (state.completed.size() > window_size_) {
    state.completed.pop_front();
  }
}

void FrameMetricsCollector::recordPresentStats(std::uint64_t present_count, std::int64_t sync_qpc) {
  auto& state = state_for(this);
  if (state.completed.empty()) {
    return;
  }

  auto& sample = state.completed.back();
  sample.present_count = present_count;
  sample.sync_qpc = sync_qpc;
  last_present_count_ = present_count;
}

FrameMetricsSnapshot FrameMetricsCollector::snapshot() const {
  const auto& state = state_for(const_cast<FrameMetricsCollector*>(this));
  FrameMetricsSnapshot snapshot{};
  snapshot.frame_count = static_cast<std::uint64_t>(state.completed.size());
  snapshot.present_count = last_present_count_;
  snapshot.latency_mode = last_present_count_ > 0 ? "dxgi_frame_statistics" : "qpc_only";

  if (state.completed.empty()) {
    return snapshot;
  }

  std::vector<double> frame_times_ms;
  std::vector<double> latencies_ms;
  frame_times_ms.reserve(state.completed.size());
  latencies_ms.reserve(state.completed.size());

  for (std::size_t index = 0; index < state.completed.size(); ++index) {
    const auto& sample = state.completed[index];
    if (sample.present_submit_qpc > sample.capture_qpc) {
      latencies_ms.push_back(qpc_to_ms(sample.present_submit_qpc - sample.capture_qpc, qpc_frequency_));
    }

    if (index > 0) {
      const auto& previous = state.completed[index - 1];
      frame_times_ms.push_back(qpc_to_ms(sample.present_submit_qpc - previous.present_submit_qpc, qpc_frequency_));
    }
  }

  if (!latencies_ms.empty()) {
    snapshot.latency_ms_avg =
      std::accumulate(latencies_ms.begin(), latencies_ms.end(), 0.0) / static_cast<double>(latencies_ms.size());
  }

  if (!frame_times_ms.empty()) {
    snapshot.frame_ms_avg =
      std::accumulate(frame_times_ms.begin(), frame_times_ms.end(), 0.0) / static_cast<double>(frame_times_ms.size());

    auto ordered = frame_times_ms;
    std::sort(ordered.begin(), ordered.end());
    const std::size_t p95_index = std::min(
      ordered.size() - 1,
      static_cast<std::size_t>(std::ceil(static_cast<double>(ordered.size()) * 0.95) - 1.0));
    snapshot.frame_ms_p95 = ordered[p95_index];

    const auto max_frame_ms = *std::max_element(frame_times_ms.begin(), frame_times_ms.end());
    snapshot.fps_min = max_frame_ms > 0.0 ? 1000.0 / max_frame_ms : 0.0;
    snapshot.fps_avg = snapshot.frame_ms_avg > 0.0 ? 1000.0 / snapshot.frame_ms_avg : 0.0;
  }

  return snapshot;
}

void RecordPresentStatsFromSwapChain(IDXGISwapChain* swap_chain, FrameMetricsCollector& collector) {
  if (swap_chain == nullptr) {
    // DXGI frame statistics are unavailable, so latency falls back to local QPC timing only.
    collector.recordPresentStats(0, 0);
    return;
  }

  DXGI_FRAME_STATISTICS stats{};
  if (SUCCEEDED(swap_chain->GetFrameStatistics(&stats))) {
    collector.recordPresentStats(stats.PresentCount, stats.SyncQPCTime.QuadPart);
    return;
  }

  // Some swap effects or drivers do not expose DXGI frame statistics; keep latency_mode=qpc_only.
  collector.recordPresentStats(0, 0);
}

}  // namespace defgame::runtime::telemetry
