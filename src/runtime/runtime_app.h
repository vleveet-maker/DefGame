#pragma once

#include <cstdint>
#include <string>
#include <memory>

#include <d3d11.h>
#include <wrl/client.h>

namespace defgame::runtime {

namespace capture {
class ICaptureBackend;
}

namespace presentation {
class Presenter;
}

namespace telemetry {
struct FrameMetricsSnapshot;
class FrameMetricsCollector;
class MetricsOverlay;
}

namespace inference {
class AiPipeline;
struct PipelineState;
}

struct RuntimeConfig {
  std::string source{"desktop"};
  std::string backend{"auto"};
  std::int32_t duration_ms{1000};
  bool metrics_overlay_enabled{false};
  bool benchmark_mode{false};
  std::uint32_t frame_limit{0};
  std::uint32_t warmup_frames{0};
  std::uint32_t capture_target_pid{0};
  std::string report_json_path{};
  std::string game_id{};
  std::string profile_tier{};
  std::string style_prompt{};
  std::string execution_lane{};
  std::string game_pace_class{};
  std::string override_mode{"auto"};
  std::string adaptive_reason{};
  std::string adaptive_source{"manual"};
  bool allow_runtime_downgrade{false};
  double adaptive_target_min_fps{0.0};
  double adaptive_max_latency_ms{0.0};
  std::wstring session_file_path{};
  std::string pipeline_mode{"baseline"};
  std::string provider{"auto"};
  std::string present_mode{"processed"};
  std::wstring inference_config_path{};
  std::wstring accelerator_config_path{};
};

class RuntimeApp {
public:
  explicit RuntimeApp(RuntimeConfig config);
  ~RuntimeApp();

  int run();

private:
  [[nodiscard]] bool create_device();
  [[nodiscard]] bool create_window();
  [[nodiscard]] bool initialize_backend();
  [[nodiscard]] bool initialize_ai_pipeline();
  [[nodiscard]] bool applyAdaptiveDowngrade();
  void maybeResizeWindowToContent(std::uint32_t frame_width, std::uint32_t frame_height);
  void syncRuntimeTitle();
  void logPipelineState() const;
  void maybeApplyAdaptiveTelemetry(const telemetry::FrameMetricsSnapshot& snapshot);
  void log(const std::string& message) const;

  RuntimeConfig config_;
  HWND window_handle_{nullptr};
  Microsoft::WRL::ComPtr<ID3D11Device> device_;
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> device_context_;
  std::unique_ptr<capture::ICaptureBackend> capture_backend_;
  std::unique_ptr<presentation::Presenter> presenter_;
  std::unique_ptr<telemetry::FrameMetricsCollector> frame_metrics_;
  std::unique_ptr<telemetry::MetricsOverlay> metrics_overlay_;
  std::unique_ptr<inference::AiPipeline> ai_pipeline_;
  std::string active_backend_label_{"unknown"};
  std::string active_latency_mode_{};
  std::string adaptive_runtime_event_{"none"};
  bool adaptive_adjustment_applied_{false};
  bool window_size_adjusted_{false};
};

}  // namespace defgame::runtime
