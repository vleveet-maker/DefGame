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
  std::string report_json_path{};
  std::string game_id{};
  std::string profile_tier{};
  std::string style_prompt{};
  std::wstring session_file_path{};
  std::string pipeline_mode{"baseline"};
  std::string provider{"auto"};
  std::wstring inference_config_path{};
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
};

}  // namespace defgame::runtime
