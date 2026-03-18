#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include <d3d11.h>
#include <wrl/client.h>

#include "capture/capture_backend.h"
#include "config/accelerator_backend_catalog.h"
#include "config/inference_profile_catalog.h"
#include "runtime/diagnostic_remaster.h"
#include "runtime/runtime_app.h"

namespace defgame::runtime::inference {

class IImageProcessor;

struct PipelineState {
  std::string requested_mode{"baseline"};
  std::string requested_provider{"auto"};
  std::string active_provider{"baseline"};
  std::string model_id{"none"};
  std::string backend_kind{"baseline"};
  std::string accelerator_device{"baseline"};
  std::string artifact_kind{"none"};
  std::string render_mode{"baseline"};
  std::string fallback_reason{};
  std::string style_prompt_mode{"not_applicable"};
  bool style_prompt_applied{false};
  bool ai_active{false};
};

class AiPipeline {
public:
  AiPipeline(
    const RuntimeConfig& config,
    ID3D11Device* device,
    ID3D11DeviceContext* device_context,
    std::function<void(const std::string&)> logger);
  ~AiPipeline();

  bool initialize();
  bool processFrame(const capture::FramePacket& input_frame, capture::FramePacket& output_frame);
  [[nodiscard]] const PipelineState& state() const;

private:
  bool initializeAiMode();
  bool initializeBaselineMode();
  bool initializeBypassMode(const std::string& reason);
  bool ensureProfilesLoaded();
  bool prepareProcessor(
    const config::InferenceProfile& profile,
    std::string_view requested_provider,
    std::string& fallback_reason);
  [[nodiscard]] config::AcceleratorBackendProfile resolveAcceleratorBackendProfile(
    const config::InferenceProfile& profile) const;
  bool readTextureToCpuImage(const capture::FramePacket& input_frame, CpuImage& image) const;
  bool uploadCpuImageToTexture(const CpuImage& image, capture::FramePacket& output_frame) const;
  CpuImage resizeImage(const CpuImage& source, std::uint32_t width, std::uint32_t height) const;
  void log(const std::string& message) const;

  const RuntimeConfig& config_;
  ID3D11Device* device_{nullptr};
  ID3D11DeviceContext* device_context_{nullptr};
  std::function<void(const std::string&)> logger_;
  PipelineState state_{};
  std::wstring resolved_config_path_;
  std::wstring resolved_accelerator_config_path_;
  std::vector<config::InferenceProfile> profiles_;
  std::vector<config::AcceleratorBackendProfile> accelerator_profiles_;
  config::InferenceProfile active_profile_{};
  config::AcceleratorBackendProfile active_backend_profile_{};
  std::unique_ptr<IImageProcessor> processor_;
};

}  // namespace defgame::runtime::inference
