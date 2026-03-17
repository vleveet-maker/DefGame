#include "runtime/ai_pipeline.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if DEFGAME_HAS_ONNXRUNTIME
#include <onnxruntime_cxx_api.h>
#endif

namespace defgame::runtime::inference {

namespace {

using Microsoft::WRL::ComPtr;

constexpr std::string_view kPipelineBaseline = "baseline";
constexpr std::string_view kPipelineAi = "ai";
constexpr std::string_view kPipelineBypass = "bypass";
constexpr std::string_view kProviderAuto = "auto";
constexpr std::string_view kProviderTensorRt = "tensorrt";
constexpr std::string_view kProviderCpu = "cpu";
constexpr std::string_view kProviderBaseline = "baseline";
constexpr std::string_view kProviderBypass = "bypass";

std::string to_utf8(std::wstring_view value) {
  if (value.empty()) {
    return {};
  }

  const int required = WideCharToMultiByte(
    CP_UTF8,
    0,
    value.data(),
    static_cast<int>(value.size()),
    nullptr,
    0,
    nullptr,
    nullptr);
  if (required <= 0) {
    return {};
  }

  std::string output(static_cast<std::size_t>(required), '\0');
  WideCharToMultiByte(
    CP_UTF8,
    0,
    value.data(),
    static_cast<int>(value.size()),
    output.data(),
    required,
    nullptr,
    nullptr);
  return output;
}

std::string normalize_ascii(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char character) {
    return static_cast<char>(std::tolower(character));
  });
  return value;
}

std::filesystem::path default_inference_config_path() {
  std::wstring module_path(MAX_PATH, L'\0');
  const DWORD written = GetModuleFileNameW(nullptr, module_path.data(), static_cast<DWORD>(module_path.size()));
  module_path.resize(written);
  return std::filesystem::path(module_path).parent_path().parent_path() / "config" / "inference_profiles.ini";
}

std::uint32_t prompt_seed(const std::string& prompt) {
  std::uint32_t seed = 2166136261u;
  for (const unsigned char character : prompt) {
    seed ^= character;
    seed *= 16777619u;
  }
  return seed;
}

std::uint8_t clamp_u8(float value) {
  return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 255.0f));
}

}  // namespace

struct CpuImage {
  std::uint32_t width{0};
  std::uint32_t height{0};
  std::vector<std::uint8_t> pixels;
};

class IImageProcessor {
public:
  virtual ~IImageProcessor() = default;
  virtual bool process(const CpuImage& input_image, CpuImage& output_image, std::string& error) = 0;
  [[nodiscard]] virtual std::string activeProvider() const = 0;
  [[nodiscard]] virtual std::string modelId() const = 0;
};

class StubImageProcessor final : public IImageProcessor {
public:
  StubImageProcessor(std::string model_id, std::string style_prompt)
    : model_id_(std::move(model_id)), style_prompt_(std::move(style_prompt)) {}

  bool process(const CpuImage& input_image, CpuImage& output_image, std::string& error) override {
    if (input_image.width == 0 || input_image.height == 0 || input_image.pixels.empty()) {
      error = "stub_input_image_empty";
      return false;
    }

    output_image = input_image;
    const std::uint32_t seed = prompt_seed(style_prompt_);
    const float contrast = 1.08f + static_cast<float>((seed >> 4) & 0x3f) / 255.0f;
    const float lift = 8.0f + static_cast<float>((seed >> 10) & 0x1f);
    const float warmth = 0.90f + static_cast<float>((seed >> 16) & 0x3f) / 255.0f;
    const float cool = 0.85f + static_cast<float>((seed >> 22) & 0x3f) / 255.0f;

    for (std::size_t index = 0; index + 3 < output_image.pixels.size(); index += 4) {
      const float blue = static_cast<float>(output_image.pixels[index + 0]);
      const float green = static_cast<float>(output_image.pixels[index + 1]);
      const float red = static_cast<float>(output_image.pixels[index + 2]);
      const float luminance = (red + green + blue) / 3.0f;

      output_image.pixels[index + 0] = clamp_u8(((blue - luminance) * contrast + luminance + lift) * cool);
      output_image.pixels[index + 1] = clamp_u8(((green - luminance) * contrast + luminance + lift));
      output_image.pixels[index + 2] = clamp_u8(((red - luminance) * contrast + luminance + lift) * warmth);
      output_image.pixels[index + 3] = 255;
    }

    return true;
  }

  [[nodiscard]] std::string activeProvider() const override {
    return "cpu";
  }

  [[nodiscard]] std::string modelId() const override {
    return model_id_;
  }

private:
  std::string model_id_;
  std::string style_prompt_;
};

#if DEFGAME_HAS_ONNXRUNTIME
class OrtImageProcessor final : public IImageProcessor {
public:
  OrtImageProcessor(std::wstring model_path, std::string model_id, std::string provider_name)
    : model_path_(std::move(model_path)),
      model_id_(std::move(model_id)),
      provider_name_(std::move(provider_name)) {}

  bool initialize(std::uint32_t width, std::uint32_t height, std::string& error) {
    try {
      if (env_ == nullptr) {
        env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "defgame");
      }

      Ort::SessionOptions session_options;
      session_options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_BASIC);
      if (provider_name_ == kProviderTensorRt) {
        Ort::ThrowOnError(OrtSessionOptionsAppendExecutionProvider_Tensorrt(session_options, 0));
      }
      session_ = std::make_unique<Ort::Session>(*env_, model_path_.c_str(), session_options);

      Ort::AllocatorWithDefaultOptions allocator;
      auto input_name = session_->GetInputNameAllocated(0, allocator);
      auto output_name = session_->GetOutputNameAllocated(0, allocator);
      input_name_ = input_name.get();
      output_name_ = output_name.get();
      input_shape_ = {1, 3, static_cast<std::int64_t>(height), static_cast<std::int64_t>(width)};
      initialized_ = true;
      return true;
    } catch (const Ort::Exception& exception) {
      error = std::string("ort_session_init_failed:") + exception.what();
      return false;
    }
  }

  bool process(const CpuImage& input_image, CpuImage& output_image, std::string& error) override {
    if (!initialized_) {
      error = "ort_processor_not_initialized";
      return false;
    }

    const std::size_t pixel_count =
      static_cast<std::size_t>(input_image.width) * static_cast<std::size_t>(input_image.height);
    std::vector<float> input_tensor_values(pixel_count * 3);
    for (std::size_t index = 0; index < pixel_count; ++index) {
      const std::size_t pixel_offset = index * 4;
      input_tensor_values[index] = static_cast<float>(input_image.pixels[pixel_offset + 2]) / 255.0f;
      input_tensor_values[pixel_count + index] =
        static_cast<float>(input_image.pixels[pixel_offset + 1]) / 255.0f;
      input_tensor_values[pixel_count * 2 + index] =
        static_cast<float>(input_image.pixels[pixel_offset + 0]) / 255.0f;
    }

    try {
      Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
      Ort::Value input_tensor = Ort::Value::CreateTensor<float>(
        memory_info,
        input_tensor_values.data(),
        input_tensor_values.size(),
        input_shape_.data(),
        input_shape_.size());

      const std::array<const char*, 1> input_names{input_name_.c_str()};
      const std::array<const char*, 1> output_names{output_name_.c_str()};
      auto output_tensors = session_->Run(
        Ort::RunOptions{nullptr},
        input_names.data(),
        &input_tensor,
        1,
        output_names.data(),
        1);
      if (output_tensors.empty() || !output_tensors.front().IsTensor()) {
        error = "ort_output_missing";
        return false;
      }

      float* output_data = output_tensors.front().GetTensorMutableData<float>();
      output_image.width = input_image.width;
      output_image.height = input_image.height;
      output_image.pixels.assign(pixel_count * 4, 0);
      for (std::size_t index = 0; index < pixel_count; ++index) {
        const float red = std::clamp(output_data[index], 0.0f, 1.0f) * 255.0f;
        const float green = std::clamp(output_data[pixel_count + index], 0.0f, 1.0f) * 255.0f;
        const float blue = std::clamp(output_data[pixel_count * 2 + index], 0.0f, 1.0f) * 255.0f;
        const std::size_t pixel_offset = index * 4;
        output_image.pixels[pixel_offset + 0] = clamp_u8(blue);
        output_image.pixels[pixel_offset + 1] = clamp_u8(green);
        output_image.pixels[pixel_offset + 2] = clamp_u8(red);
        output_image.pixels[pixel_offset + 3] = 255;
      }
      return true;
    } catch (const Ort::Exception& exception) {
      error = std::string("ort_run_failed:") + exception.what();
      return false;
    }
  }

  [[nodiscard]] std::string activeProvider() const override {
    return provider_name_;
  }

  [[nodiscard]] std::string modelId() const override {
    return model_id_;
  }

private:
  std::wstring model_path_;
  std::string model_id_;
  std::string provider_name_;
  std::unique_ptr<Ort::Env> env_;
  std::unique_ptr<Ort::Session> session_;
  std::string input_name_;
  std::string output_name_;
  std::array<std::int64_t, 4> input_shape_{};
  bool initialized_{false};
};
#endif

AiPipeline::AiPipeline(
  const RuntimeConfig& config,
  ID3D11Device* device,
  ID3D11DeviceContext* device_context,
  std::function<void(const std::string&)> logger)
  : config_(config),
    device_(device),
    device_context_(device_context),
    logger_(std::move(logger)) {}

AiPipeline::~AiPipeline() = default;

bool AiPipeline::initialize() {
  state_.requested_mode = normalize_ascii(config_.pipeline_mode);
  if (state_.requested_mode.empty()) {
    state_.requested_mode = std::string(kPipelineBaseline);
  }
  state_.requested_provider = normalize_ascii(config_.provider);
  if (state_.requested_provider.empty()) {
    state_.requested_provider = std::string(kProviderAuto);
  }

  if (state_.requested_mode == kPipelineBaseline) {
    return initializeBaselineMode();
  }
  if (state_.requested_mode == kPipelineBypass) {
    return initializeBypassMode("forced_bypass");
  }
  if (state_.requested_mode == kPipelineAi) {
    return initializeAiMode();
  }

  state_.requested_mode = std::string(kPipelineBypass);
  return initializeBypassMode("unknown_pipeline_mode");
}

bool AiPipeline::processFrame(const capture::FramePacket& input_frame, capture::FramePacket& output_frame) {
  if (!state_.ai_active || processor_ == nullptr) {
    output_frame = input_frame;
    return true;
  }

  CpuImage source_image;
  if (!readTextureToCpuImage(input_frame, source_image)) {
    output_frame = input_frame;
    state_.ai_active = false;
    state_.active_provider = std::string(kProviderBypass);
    if (state_.fallback_reason.empty()) {
      state_.fallback_reason = "texture_readback_failed";
    }
    return true;
  }

  const std::uint32_t internal_width =
    active_profile_.internal_width == 0 ? source_image.width : active_profile_.internal_width;
  const std::uint32_t internal_height =
    active_profile_.internal_height == 0 ? source_image.height : active_profile_.internal_height;

  const CpuImage internal_input = resizeImage(source_image, internal_width, internal_height);
  CpuImage internal_output;
  std::string error;
  if (!processor_->process(internal_input, internal_output, error)) {
    output_frame = input_frame;
    state_.ai_active = false;
    state_.active_provider = std::string(kProviderBypass);
    state_.fallback_reason = error;
    processor_.reset();
    return true;
  }

  const CpuImage upscaled_output = resizeImage(internal_output, source_image.width, source_image.height);
  if (!uploadCpuImageToTexture(upscaled_output, output_frame)) {
    output_frame = input_frame;
    state_.ai_active = false;
    state_.active_provider = std::string(kProviderBypass);
    state_.fallback_reason = "texture_upload_failed";
    processor_.reset();
    return true;
  }

  output_frame.width = input_frame.width;
  output_frame.height = input_frame.height;
  output_frame.rotated = input_frame.rotated;
  return true;
}

const PipelineState& AiPipeline::state() const {
  return state_;
}

bool AiPipeline::initializeAiMode() {
  if (!ensureProfilesLoaded()) {
    return initializeBypassMode("inference_config_missing");
  }

  const std::string requested_tier =
    config_.profile_tier.empty() ? std::string("safe") : normalize_ascii(config_.profile_tier);
  const auto selected_profile = config::FindInferenceProfileForTier(profiles_, requested_tier);
  if (!selected_profile) {
    return initializeBypassMode("profile_tier_not_found");
  }

  active_profile_ = *selected_profile;
  std::string fallback_reason;
  if (!prepareProcessor(active_profile_, state_.requested_provider, fallback_reason)) {
    return initializeBypassMode(fallback_reason.empty() ? "processor_init_failed" : fallback_reason);
  }

  state_.active_provider = processor_->activeProvider();
  state_.model_id = processor_->modelId();
  state_.fallback_reason = fallback_reason;
  state_.ai_active = true;
  return true;
}

bool AiPipeline::initializeBaselineMode() {
  state_.active_provider = std::string(kProviderBaseline);
  state_.model_id = "none";
  state_.fallback_reason.clear();
  state_.ai_active = false;
  return true;
}

bool AiPipeline::initializeBypassMode(const std::string& reason) {
  state_.active_provider = std::string(kProviderBypass);
  state_.model_id = "none";
  state_.fallback_reason = reason;
  state_.ai_active = false;
  processor_.reset();
  return true;
}

bool AiPipeline::ensureProfilesLoaded() {
  resolved_config_path_ = config_.inference_config_path.empty()
                            ? default_inference_config_path().wstring()
                            : config_.inference_config_path;
  if (!std::filesystem::exists(resolved_config_path_)) {
    return false;
  }

  profiles_ = config::LoadInferenceProfiles(resolved_config_path_);
  return !profiles_.empty();
}

bool AiPipeline::prepareProcessor(
  const config::InferenceProfile& profile,
  std::string_view requested_provider,
  std::string& fallback_reason) {
  const auto model_path_utf8 = normalize_ascii(to_utf8(profile.model_path));
  if (profile.model_path.empty()) {
    fallback_reason = "model_path_missing";
    return false;
  }

  std::string preferred_provider = normalize_ascii(std::string(requested_provider));
  if (preferred_provider == kProviderAuto) {
    preferred_provider = profile.preferred_provider.empty() ? std::string(kProviderCpu) : profile.preferred_provider;
  }

  auto create_cpu_processor = [&]() -> bool {
    if (model_path_utf8.starts_with("stub://")) {
      processor_ = std::make_unique<StubImageProcessor>(
        profile.model_id.empty() ? std::string("stub-model") : profile.model_id,
        config_.style_prompt);
      return true;
    }

    if (!std::filesystem::exists(profile.model_path)) {
      fallback_reason = "model_file_missing";
      return false;
    }

#if DEFGAME_HAS_ONNXRUNTIME
    auto ort_processor = std::make_unique<OrtImageProcessor>(
      profile.model_path,
      profile.model_id.empty() ? std::string("external-onnx-model") : profile.model_id,
      std::string(kProviderCpu));
    std::string ort_error;
    if (!ort_processor->initialize(
          profile.internal_width == 0 ? 640U : profile.internal_width,
          profile.internal_height == 0 ? 360U : profile.internal_height,
          ort_error)) {
      fallback_reason = ort_error;
      return false;
    }
    processor_ = std::move(ort_processor);
    return true;
#else
    fallback_reason = "onnxruntime_not_enabled";
    return false;
#endif
  };

  auto create_tensorrt_processor = [&]() -> bool {
    if (model_path_utf8.starts_with("stub://")) {
      fallback_reason = "tensorrt_stub_model_fallback";
      return false;
    }

    if (!std::filesystem::exists(profile.model_path)) {
      fallback_reason = "model_file_missing";
      return false;
    }

#if DEFGAME_HAS_ONNXRUNTIME
    auto ort_processor = std::make_unique<OrtImageProcessor>(
      profile.model_path,
      profile.model_id.empty() ? std::string("external-onnx-model") : profile.model_id,
      std::string(kProviderTensorRt));
    std::string ort_error;
    if (!ort_processor->initialize(
          profile.internal_width == 0 ? 640U : profile.internal_width,
          profile.internal_height == 0 ? 360U : profile.internal_height,
          ort_error)) {
      fallback_reason = ort_error;
      return false;
    }
    processor_ = std::move(ort_processor);
    return true;
#else
    fallback_reason = "onnxruntime_not_enabled";
    return false;
#endif
  };

  if (preferred_provider == kProviderCpu) {
    return create_cpu_processor();
  }

  if (preferred_provider == kProviderTensorRt) {
    const bool can_cpu_fallback =
      profile.allow_cpu_fallback ||
      normalize_ascii(profile.fallback_provider) == kProviderCpu;
    if (create_tensorrt_processor()) {
      return true;
    }
    if (!can_cpu_fallback) {
      return false;
    }
    return create_cpu_processor();
  }

  fallback_reason = "unsupported_provider";
  return false;
}

bool AiPipeline::readTextureToCpuImage(const capture::FramePacket& input_frame, CpuImage& image) const {
  if (input_frame.texture == nullptr) {
    return false;
  }

  D3D11_TEXTURE2D_DESC source_desc{};
  input_frame.texture->GetDesc(&source_desc);

  D3D11_TEXTURE2D_DESC staging_desc = source_desc;
  staging_desc.BindFlags = 0;
  staging_desc.MiscFlags = 0;
  staging_desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
  staging_desc.Usage = D3D11_USAGE_STAGING;

  ComPtr<ID3D11Texture2D> staging_texture;
  if (FAILED(device_->CreateTexture2D(&staging_desc, nullptr, &staging_texture))) {
    return false;
  }

  device_context_->CopyResource(staging_texture.Get(), input_frame.texture.Get());

  D3D11_MAPPED_SUBRESOURCE mapped{};
  if (FAILED(device_context_->Map(staging_texture.Get(), 0, D3D11_MAP_READ, 0, &mapped))) {
    return false;
  }

  image.width = source_desc.Width;
  image.height = source_desc.Height;
  image.pixels.assign(static_cast<std::size_t>(image.width) * image.height * 4, 0);
  for (std::uint32_t y = 0; y < image.height; ++y) {
    const auto* row = static_cast<const std::uint8_t*>(mapped.pData) + static_cast<std::size_t>(mapped.RowPitch) * y;
    auto* destination = image.pixels.data() + static_cast<std::size_t>(y) * image.width * 4;
    std::memcpy(destination, row, static_cast<std::size_t>(image.width) * 4);
  }

  device_context_->Unmap(staging_texture.Get(), 0);
  return true;
}

bool AiPipeline::uploadCpuImageToTexture(const CpuImage& image, capture::FramePacket& output_frame) const {
  if (image.width == 0 || image.height == 0 || image.pixels.empty()) {
    return false;
  }

  D3D11_TEXTURE2D_DESC desc{};
  desc.Width = image.width;
  desc.Height = image.height;
  desc.MipLevels = 1;
  desc.ArraySize = 1;
  desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  desc.SampleDesc.Count = 1;
  desc.Usage = D3D11_USAGE_DEFAULT;
  desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

  D3D11_SUBRESOURCE_DATA data{};
  data.pSysMem = image.pixels.data();
  data.SysMemPitch = image.width * 4;

  ComPtr<ID3D11Texture2D> texture;
  if (FAILED(device_->CreateTexture2D(&desc, &data, &texture))) {
    return false;
  }

  output_frame.texture = texture;
  output_frame.format = DXGI_FORMAT_B8G8R8A8_UNORM;
  output_frame.width = image.width;
  output_frame.height = image.height;
  output_frame.rotated = false;
  return true;
}

CpuImage AiPipeline::resizeImage(const CpuImage& source, std::uint32_t width, std::uint32_t height) const {
  if (width == 0 || height == 0 || source.width == 0 || source.height == 0 || source.pixels.empty()) {
    return {};
  }
  if (source.width == width && source.height == height) {
    return source;
  }

  CpuImage resized;
  resized.width = width;
  resized.height = height;
  resized.pixels.assign(static_cast<std::size_t>(width) * height * 4, 0);

  const float x_scale = static_cast<float>(source.width) / static_cast<float>(width);
  const float y_scale = static_cast<float>(source.height) / static_cast<float>(height);
  for (std::uint32_t y = 0; y < height; ++y) {
    const std::uint32_t source_y = std::min(static_cast<std::uint32_t>(y * y_scale), source.height - 1);
    for (std::uint32_t x = 0; x < width; ++x) {
      const std::uint32_t source_x = std::min(static_cast<std::uint32_t>(x * x_scale), source.width - 1);
      const std::size_t source_offset = (static_cast<std::size_t>(source_y) * source.width + source_x) * 4;
      const std::size_t destination_offset = (static_cast<std::size_t>(y) * width + x) * 4;
      for (std::size_t channel = 0; channel < 4; ++channel) {
        resized.pixels[destination_offset + channel] = source.pixels[source_offset + channel];
      }
    }
  }

  return resized;
}

void AiPipeline::log(const std::string& message) const {
  if (logger_) {
    logger_(message);
  }
}

}  // namespace defgame::runtime::inference
