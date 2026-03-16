#pragma once

#include <cstdint>
#include <string>

namespace defgame::runtime {

struct RuntimeConfig {
  std::string source{"desktop"};
  std::string backend{"auto"};
  std::int32_t duration_ms{1000};
  bool metrics_overlay_enabled{false};
  bool benchmark_mode{false};
  std::uint32_t frame_limit{0};
  std::uint32_t warmup_frames{0};
  std::string report_json_path{};
};

class RuntimeApp {
public:
  explicit RuntimeApp(RuntimeConfig config);

  int run();

private:
  [[nodiscard]] bool create_device();
  [[nodiscard]] bool create_window();
  [[nodiscard]] bool initialize_backend();
  void log(const std::string& message) const;

  RuntimeConfig config_;
};

}  // namespace defgame::runtime
