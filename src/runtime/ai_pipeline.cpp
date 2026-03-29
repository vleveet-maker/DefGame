#include "runtime/ai_pipeline.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cwctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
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
constexpr std::string_view kProviderOpenVino = "openvino";
constexpr std::string_view kProviderDirectMl = "directml";
constexpr std::string_view kProviderTensorRt = "tensorrt";
constexpr std::string_view kProviderCpu = "cpu";
constexpr std::string_view kProviderBaseline = "baseline";
constexpr std::string_view kProviderBypass = "bypass";
constexpr std::string_view kBackendDiagnostic = "diagnostic_remaster";
constexpr std::string_view kBackendOpenVino = "openvino";
constexpr std::string_view kBackendOpenVinoGenAi = "openvino_genai";
constexpr std::string_view kBackendDirectMl = "directml";
constexpr std::string_view kBackendTensorRt = "tensorrt";
constexpr std::string_view kBackendCpu = "cpu";
constexpr std::string_view kBackendBypass = "bypass";
constexpr std::string_view kBackendBaseline = "baseline";
constexpr std::string_view kArtifactProceduralFilter = "procedural_filter";
constexpr std::string_view kArtifactOnnx = "onnx";
constexpr std::string_view kArtifactPipelineDir = "pipeline_dir";
constexpr std::string_view kArtifactNone = "none";
constexpr std::string_view kStylePromptApplied = "applied";
constexpr std::string_view kStylePromptRecordedOnly = "recorded_only";
constexpr std::string_view kStylePromptNotApplicable = "not_applicable";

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

std::wstring normalize_wide_ascii(std::wstring value) {
  std::transform(value.begin(), value.end(), value.begin(), [](wchar_t character) {
    return static_cast<wchar_t>(std::towlower(character));
  });
  return value;
}

std::wstring widen_ascii(std::string_view value) {
  return std::wstring(value.begin(), value.end());
}

std::filesystem::path default_inference_config_path() {
  std::wstring module_path(MAX_PATH, L'\0');
  const DWORD written = GetModuleFileNameW(nullptr, module_path.data(), static_cast<DWORD>(module_path.size()));
  module_path.resize(written);
  return std::filesystem::path(module_path).parent_path().parent_path() / "config" / "inference_profiles.ini";
}

std::filesystem::path default_accelerator_config_path() {
  std::wstring module_path(MAX_PATH, L'\0');
  const DWORD written = GetModuleFileNameW(nullptr, module_path.data(), static_cast<DWORD>(module_path.size()));
  module_path.resize(written);
  return std::filesystem::path(module_path).parent_path().parent_path() / "config" / "accelerator_backends.ini";
}

std::wstring expand_environment_strings(std::wstring value) {
  if (value.empty()) {
    return value;
  }

  std::vector<wchar_t> buffer(512, L'\0');
  DWORD written = ExpandEnvironmentStringsW(value.c_str(), buffer.data(), static_cast<DWORD>(buffer.size()));
  while (written > buffer.size()) {
    buffer.assign(written, L'\0');
    written = ExpandEnvironmentStringsW(value.c_str(), buffer.data(), static_cast<DWORD>(buffer.size()));
  }

  if (written == 0) {
    return value;
  }

  return std::wstring(buffer.data(), written - 1);
}

std::string resolve_stage_device(std::wstring value, std::string_view fallback_device) {
  const auto resolved = to_utf8(expand_environment_strings(std::move(value)));
  if (!resolved.empty()) {
    return resolved;
  }
  return std::string(fallback_device);
}

std::string format_device_route_label(
  std::string shared_device,
  std::string text_encode_device,
  std::string denoise_device,
  std::string vae_device) {
  if (text_encode_device.empty()) {
    text_encode_device = shared_device;
  }
  if (denoise_device.empty()) {
    denoise_device = shared_device;
  }
  if (vae_device.empty()) {
    vae_device = shared_device;
  }

  if (!text_encode_device.empty() &&
      text_encode_device == denoise_device &&
      denoise_device == vae_device) {
    return text_encode_device;
  }

  return text_encode_device + "/" + denoise_device + "/" + vae_device;
}

bool starts_with_stub(std::wstring_view value) {
  return normalize_ascii(to_utf8(value)).starts_with("stub://");
}

std::wstring first_non_empty(std::wstring primary, std::wstring_view fallback) {
  if (!primary.empty()) {
    return primary;
  }
  return std::wstring(fallback);
}

std::uint8_t clamp_u8(float value) {
  return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 255.0f));
}

std::filesystem::path module_directory() {
  std::wstring module_path(MAX_PATH, L'\0');
  const DWORD written = GetModuleFileNameW(nullptr, module_path.data(), static_cast<DWORD>(module_path.size()));
  module_path.resize(written);
  return std::filesystem::path(module_path).parent_path();
}

std::filesystem::path worker_script_path() {
  const auto exe_dir = module_directory();
  const std::array<std::filesystem::path, 4> candidates{
    exe_dir / "scripts" / "openvino_genai_worker.py",
    exe_dir.parent_path() / "scripts" / "openvino_genai_worker.py",
    exe_dir.parent_path().parent_path() / "scripts" / "openvino_genai_worker.py",
    exe_dir.parent_path().parent_path().parent_path() / "scripts" / "openvino_genai_worker.py",
  };
  for (const auto& candidate : candidates) {
    if (std::filesystem::exists(candidate)) {
      return candidate;
    }
  }

  const std::array<std::filesystem::path, 2> fallback_candidates{
    std::filesystem::current_path() / "scripts" / "openvino_genai_worker.py",
    exe_dir.parent_path() / "openvino_genai_worker.py",
  };
  for (const auto& candidate : fallback_candidates) {
    if (std::filesystem::exists(candidate)) {
      return candidate;
    }
  }
  return candidates.front();
}

std::wstring utf8_to_wide(std::string_view value) {
  if (value.empty()) {
    return {};
  }

  const int required = MultiByteToWideChar(
    CP_UTF8,
    0,
    value.data(),
    static_cast<int>(value.size()),
    nullptr,
    0);
  if (required <= 0) {
    return {};
  }

  std::wstring output(static_cast<std::size_t>(required), L'\0');
  MultiByteToWideChar(
    CP_UTF8,
    0,
    value.data(),
    static_cast<int>(value.size()),
    output.data(),
    required);
  return output;
}

std::string escape_json(std::string_view value) {
  std::string output;
  output.reserve(value.size() + 16);
  for (const char character : value) {
    switch (character) {
      case '\\':
        output += "\\\\";
        break;
      case '"':
        output += "\\\"";
        break;
      case '\n':
        output += "\\n";
        break;
      case '\r':
        output += "\\r";
        break;
      case '\t':
        output += "\\t";
        break;
      default:
        output.push_back(character);
        break;
    }
  }
  return output;
}

std::optional<std::string> extract_json_string(std::string_view json, std::string_view key) {
  const std::string marker = '"' + std::string(key) + "\":";
  const std::size_t key_pos = json.find(marker);
  if (key_pos == std::string_view::npos) {
    return std::nullopt;
  }
  std::size_t cursor = key_pos + marker.size();
  while (cursor < json.size() && std::isspace(static_cast<unsigned char>(json[cursor])) != 0) {
    ++cursor;
  }
  if (cursor >= json.size() || json[cursor] != '"') {
    return std::nullopt;
  }
  ++cursor;

  std::string output;
  bool escape = false;
  while (cursor < json.size()) {
    const char character = json[cursor++];
    if (escape) {
      switch (character) {
        case 'n':
          output.push_back('\n');
          break;
        case 'r':
          output.push_back('\r');
          break;
        case 't':
          output.push_back('\t');
          break;
        default:
          output.push_back(character);
          break;
      }
      escape = false;
      continue;
    }
    if (character == '\\') {
      escape = true;
      continue;
    }
    if (character == '"') {
      return output;
    }
    output.push_back(character);
  }
  return std::nullopt;
}

std::optional<std::uint32_t> extract_json_u32(std::string_view json, std::string_view key) {
  const std::string marker = '"' + std::string(key) + "\":";
  const std::size_t key_pos = json.find(marker);
  if (key_pos == std::string_view::npos) {
    return std::nullopt;
  }
  std::size_t cursor = key_pos + marker.size();
  while (cursor < json.size() && std::isspace(static_cast<unsigned char>(json[cursor])) != 0) {
    ++cursor;
  }
  std::size_t end = cursor;
  while (end < json.size() && std::isdigit(static_cast<unsigned char>(json[end])) != 0) {
    ++end;
  }
  if (end == cursor) {
    return std::nullopt;
  }
  return static_cast<std::uint32_t>(std::stoul(std::string(json.substr(cursor, end - cursor))));
}

}  // namespace

class IImageProcessor {
public:
  virtual ~IImageProcessor() = default;
  virtual bool process(const CpuImage& input_image, CpuImage& output_image, std::string& error) = 0;
  [[nodiscard]] virtual std::string activeProvider() const = 0;
  [[nodiscard]] virtual std::string modelId() const = 0;
  [[nodiscard]] virtual std::string backendKind() const = 0;
  [[nodiscard]] virtual std::string acceleratorDevice() const = 0;
  [[nodiscard]] virtual std::string artifactKind() const = 0;
  [[nodiscard]] virtual std::string stylePromptMode() const = 0;
};

class DiagnosticRemasterProcessor final : public IImageProcessor {
public:
  DiagnosticRemasterProcessor(
    std::string model_id,
    std::string accelerator_device,
    std::string artifact_kind,
    std::string style_prompt_mode)
    : model_id_(std::move(model_id)),
      accelerator_device_(std::move(accelerator_device)),
      artifact_kind_(std::move(artifact_kind)),
      style_prompt_mode_(std::move(style_prompt_mode)) {}

  bool process(const CpuImage& input_image, CpuImage& output_image, std::string& error) override {
    return ApplyDiagnosticRemaster(input_image, output_image, error);
  }

  [[nodiscard]] std::string activeProvider() const override {
    return "cpu";
  }

  [[nodiscard]] std::string modelId() const override {
    return model_id_;
  }

  [[nodiscard]] std::string backendKind() const override {
    return std::string(kBackendDiagnostic);
  }

  [[nodiscard]] std::string acceleratorDevice() const override {
    return accelerator_device_;
  }

  [[nodiscard]] std::string artifactKind() const override {
    return artifact_kind_;
  }

  [[nodiscard]] std::string stylePromptMode() const override {
    return style_prompt_mode_;
  }

private:
  std::string model_id_;
  std::string accelerator_device_;
  std::string artifact_kind_;
  std::string style_prompt_mode_;
};

#if DEFGAME_HAS_ONNXRUNTIME
class OrtImageProcessor final : public IImageProcessor {
public:
  OrtImageProcessor(
    std::wstring model_path,
    std::string model_id,
    std::string provider_name,
    std::string backend_kind,
    std::string accelerator_device,
    std::string artifact_kind,
    std::string style_prompt_mode,
    std::wstring load_config_json,
    std::wstring cache_dir)
    : model_path_(std::move(model_path)),
      model_id_(std::move(model_id)),
      provider_name_(std::move(provider_name)),
      backend_kind_(std::move(backend_kind)),
      accelerator_device_(std::move(accelerator_device)),
      artifact_kind_(std::move(artifact_kind)),
      style_prompt_mode_(std::move(style_prompt_mode)),
      load_config_json_(std::move(load_config_json)),
      cache_dir_(std::move(cache_dir)) {}

  bool initialize(std::uint32_t width, std::uint32_t height, std::string& error) {
    try {
      if (env_ == nullptr) {
        env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "defgame");
      }

      Ort::SessionOptions session_options;
      session_options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_BASIC);
      session_options.DisableMemPattern();
      session_options.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);
      if (provider_name_ == kProviderOpenVino) {
        std::unordered_map<std::string, std::string> provider_options;
        if (!accelerator_device_.empty()) {
          provider_options.emplace("device_type", accelerator_device_);
        }
        if (!cache_dir_.empty()) {
          provider_options.emplace("cache_dir", to_utf8(cache_dir_));
        }
        if (!load_config_json_.empty()) {
          provider_options.emplace("load_config", to_utf8(load_config_json_));
        }
        session_options.AppendExecutionProvider_OpenVINO_V2(provider_options);
      }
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

  [[nodiscard]] std::string backendKind() const override {
    return backend_kind_;
  }

  [[nodiscard]] std::string acceleratorDevice() const override {
    return accelerator_device_;
  }

  [[nodiscard]] std::string artifactKind() const override {
    return artifact_kind_;
  }

  [[nodiscard]] std::string stylePromptMode() const override {
    return style_prompt_mode_;
  }

private:
  std::wstring model_path_;
  std::string model_id_;
  std::string provider_name_;
  std::string backend_kind_;
  std::string accelerator_device_;
  std::string artifact_kind_;
  std::string style_prompt_mode_;
  std::wstring load_config_json_;
  std::wstring cache_dir_;
  std::unique_ptr<Ort::Env> env_;
  std::unique_ptr<Ort::Session> session_;
  std::string input_name_;
  std::string output_name_;
  std::array<std::int64_t, 4> input_shape_{};
  bool initialized_{false};
};
#endif

class OpenVinoGenAiImageProcessor final : public IImageProcessor {
public:
  OpenVinoGenAiImageProcessor(
    std::filesystem::path pipeline_directory,
    std::string model_id,
    std::string accelerator_device,
    std::string text_encode_device,
    std::string denoise_device,
    std::string vae_device,
    std::string artifact_kind,
    std::string style_prompt_mode,
    std::string style_prompt,
    std::wstring cache_dir,
    std::wstring performance_hint,
    std::uint32_t num_inference_steps,
    double strength,
    double guidance_scale)
    : pipeline_directory_(std::move(pipeline_directory)),
      model_id_(std::move(model_id)),
      accelerator_device_(format_device_route_label(
        accelerator_device,
        text_encode_device,
        denoise_device,
        vae_device)),
      shared_device_(std::move(accelerator_device)),
      text_encode_device_(std::move(text_encode_device)),
      denoise_device_(std::move(denoise_device)),
      vae_device_(std::move(vae_device)),
      artifact_kind_(std::move(artifact_kind)),
      style_prompt_mode_(std::move(style_prompt_mode)),
      style_prompt_(std::move(style_prompt)),
      cache_dir_(std::move(cache_dir)),
      performance_hint_(std::move(performance_hint)),
      num_inference_steps_(num_inference_steps),
      strength_(strength),
      guidance_scale_(guidance_scale) {}

  ~OpenVinoGenAiImageProcessor() override {
    shutdownWorker();
  }

  bool initialize(std::string& error) {
    if (!std::filesystem::exists(pipeline_directory_)) {
      error = "pipeline_dir_missing";
      return false;
    }
    if (!std::filesystem::is_directory(pipeline_directory_)) {
      error = "pipeline_dir_not_directory";
      return false;
    }

    const auto script_path = worker_script_path();
    if (!std::filesystem::exists(script_path)) {
      error = "openvino_genai_worker_missing";
      return false;
    }

    const std::wstring local_app_data = expand_environment_strings(L"%LOCALAPPDATA%");
    temp_directory_ = (local_app_data.empty() ? std::filesystem::temp_directory_path() : std::filesystem::path(local_app_data))
                      / "DefGame"
                      / "tmp"
                      / "openvino_genai";
    std::error_code ec;
    std::filesystem::create_directories(temp_directory_, ec);

    return launchWorker(script_path, error);
  }

  bool process(const CpuImage& input_image, CpuImage& output_image, std::string& error) override {
    if (!initialized_) {
      error = "openvino_genai_processor_not_initialized";
      return false;
    }

    const std::filesystem::path input_path = temp_directory_ / "frame-input.raw";
    const std::filesystem::path output_path = temp_directory_ / "frame-output.raw";
    if (!writeRawImage(input_path, input_image, error)) {
      return false;
    }

    std::ostringstream request;
    request << "{"
            << "\"cmd\":\"process\","
            << "\"input_path\":\"" << escape_json(to_utf8(input_path.wstring())) << "\","
            << "\"output_path\":\"" << escape_json(to_utf8(output_path.wstring())) << "\","
            << "\"width\":" << input_image.width << ','
            << "\"height\":" << input_image.height << ','
            << "\"prompt\":\"" << escape_json(resolvePrompt()) << "\""
            << "}\n";

    if (!writeLine(request.str(), error)) {
      return false;
    }

    std::string response;
    if (!readLine(response, error)) {
      return false;
    }

    const auto status = extract_json_string(response, "status");
    if (!status || *status != "ok") {
      error = extract_json_string(response, "error").value_or("openvino_genai_process_failed");
      return false;
    }

    const auto width = extract_json_u32(response, "width");
    const auto height = extract_json_u32(response, "height");
    if (!width || !height) {
      error = "openvino_genai_response_invalid";
      return false;
    }

    if (!readRawImage(output_path, *width, *height, output_image, error)) {
      return false;
    }
    return true;
  }

  [[nodiscard]] std::string activeProvider() const override {
    return std::string(kProviderOpenVino);
  }

  [[nodiscard]] std::string modelId() const override {
    return model_id_;
  }

  [[nodiscard]] std::string backendKind() const override {
    return std::string(kBackendOpenVinoGenAi);
  }

  [[nodiscard]] std::string acceleratorDevice() const override {
    return accelerator_device_;
  }

  [[nodiscard]] std::string artifactKind() const override {
    return artifact_kind_;
  }

  [[nodiscard]] std::string stylePromptMode() const override {
    return style_prompt_mode_;
  }

private:
  [[nodiscard]] std::string resolvePrompt() const {
    if (!style_prompt_.empty()) {
      return style_prompt_;
    }
    return "preserve original game art, cleaner textures, readable ui, natural remaster";
  }

  bool launchWorker(const std::filesystem::path& script_path, std::string& error) {
    SECURITY_ATTRIBUTES attrs{};
    attrs.nLength = sizeof(attrs);
    attrs.bInheritHandle = TRUE;

    HANDLE worker_stdout_write = nullptr;
    HANDLE worker_stdin_read = nullptr;
    if (!CreatePipe(&worker_stdout_read_, &worker_stdout_write, &attrs, 0) ||
        !CreatePipe(&worker_stdin_read, &worker_stdin_write_, &attrs, 0)) {
      error = "openvino_genai_worker_pipe_failed";
      closeHandle(worker_stdout_write);
      closeHandle(worker_stdin_read);
      shutdownWorker();
      return false;
    }

    SetHandleInformation(worker_stdout_read_, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(worker_stdin_write_, HANDLE_FLAG_INHERIT, 0);

    std::wstringstream command_line;
    command_line << L"python -u \"" << script_path.wstring() << L"\" --mode server"
                 << L" --pipeline-dir \"" << pipeline_directory_.wstring() << L"\""
                 << L" --device \"" << utf8_to_wide(shared_device_) << L"\""
                 << L" --num-inference-steps \"" << num_inference_steps_ << L"\""
                 << L" --strength \"" << strength_ << L"\""
                 << L" --guidance-scale \"" << guidance_scale_ << L"\"";
    if (!text_encode_device_.empty()) {
      command_line << L" --text-device \"" << utf8_to_wide(text_encode_device_) << L"\"";
    }
    if (!denoise_device_.empty()) {
      command_line << L" --denoise-device \"" << utf8_to_wide(denoise_device_) << L"\"";
    }
    if (!vae_device_.empty()) {
      command_line << L" --vae-device \"" << utf8_to_wide(vae_device_) << L"\"";
    }
    if (!cache_dir_.empty()) {
      command_line << L" --cache-dir \"" << cache_dir_ << L"\"";
    }
    if (!performance_hint_.empty()) {
      command_line << L" --performance-hint \"" << performance_hint_ << L"\"";
    }
    std::wstring mutable_command = command_line.str();
    mutable_command.push_back(L'\0');

    STARTUPINFOW startup_info{};
    startup_info.cb = sizeof(startup_info);
    startup_info.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    startup_info.hStdInput = worker_stdin_read;
    startup_info.hStdOutput = worker_stdout_write;
    startup_info.hStdError = worker_stdout_write;
    startup_info.wShowWindow = SW_HIDE;

    ZeroMemory(&process_information_, sizeof(process_information_));
    const BOOL created = CreateProcessW(
      nullptr,
      mutable_command.data(),
      nullptr,
      nullptr,
      TRUE,
      CREATE_NO_WINDOW,
      nullptr,
      script_path.parent_path().wstring().c_str(),
      &startup_info,
      &process_information_);

    closeHandle(worker_stdout_write);
    closeHandle(worker_stdin_read);

    if (!created) {
      shutdownWorker();
      error = "openvino_genai_worker_launch_failed";
      return false;
    }

    std::string response;
    if (!readLine(response, error)) {
      shutdownWorker();
      return false;
    }
    const auto status = extract_json_string(response, "status");
    if (!status || *status != "ready") {
      error = extract_json_string(response, "error").value_or("openvino_genai_worker_start_failed");
      shutdownWorker();
      return false;
    }

    initialized_ = true;
    return true;
  }

  bool writeLine(const std::string& line, std::string& error) const {
    if (worker_stdin_write_ == nullptr) {
      error = "openvino_genai_worker_stdin_missing";
      return false;
    }
    DWORD written = 0;
    if (!WriteFile(worker_stdin_write_, line.data(), static_cast<DWORD>(line.size()), &written, nullptr) ||
        written != line.size()) {
      error = "openvino_genai_worker_write_failed";
      return false;
    }
    return true;
  }

  bool readLine(std::string& line, std::string& error) const {
    line.clear();
    if (worker_stdout_read_ == nullptr) {
      error = "openvino_genai_worker_stdout_missing";
      return false;
    }

    char character = '\0';
    DWORD bytes_read = 0;
    while (ReadFile(worker_stdout_read_, &character, 1, &bytes_read, nullptr) && bytes_read == 1) {
      if (character == '\n') {
        return true;
      }
      if (character != '\r') {
        line.push_back(character);
      }
    }

    error = line.empty() ? "openvino_genai_worker_read_failed" : line;
    return false;
  }

  bool writeRawImage(const std::filesystem::path& path, const CpuImage& image, std::string& error) const {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream.is_open()) {
      error = "openvino_genai_input_write_failed";
      return false;
    }
    stream.write(reinterpret_cast<const char*>(image.pixels.data()), static_cast<std::streamsize>(image.pixels.size()));
    if (!stream.good()) {
      error = "openvino_genai_input_write_failed";
      return false;
    }
    return true;
  }

  bool readRawImage(
    const std::filesystem::path& path,
    std::uint32_t width,
    std::uint32_t height,
    CpuImage& image,
    std::string& error) const {
    std::ifstream stream(path, std::ios::binary);
    if (!stream.is_open()) {
      error = "openvino_genai_output_read_failed";
      return false;
    }
    const std::size_t expected_size = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
    image.width = width;
    image.height = height;
    image.pixels.assign(expected_size, 0);
    stream.read(reinterpret_cast<char*>(image.pixels.data()), static_cast<std::streamsize>(expected_size));
    if (stream.gcount() != static_cast<std::streamsize>(expected_size)) {
      error = "openvino_genai_output_size_mismatch";
      return false;
    }
    return true;
  }

  void closeHandle(HANDLE handle) const {
    if (handle != nullptr) {
      CloseHandle(handle);
    }
  }

  void shutdownWorker() {
    if (process_information_.hProcess != nullptr) {
      std::string ignored_error;
      const std::string shutdown_message = "{\"cmd\":\"shutdown\"}\n";
      (void)writeLine(shutdown_message, ignored_error);
      WaitForSingleObject(process_information_.hProcess, 2000);
    }
    closeHandle(process_information_.hThread);
    closeHandle(process_information_.hProcess);
    process_information_.hThread = nullptr;
    process_information_.hProcess = nullptr;
    closeHandle(worker_stdout_read_);
    closeHandle(worker_stdin_write_);
    worker_stdout_read_ = nullptr;
    worker_stdin_write_ = nullptr;
    initialized_ = false;
  }

  std::filesystem::path pipeline_directory_;
  std::string model_id_;
  std::string accelerator_device_;
  std::string shared_device_;
  std::string text_encode_device_;
  std::string denoise_device_;
  std::string vae_device_;
  std::string artifact_kind_;
  std::string style_prompt_mode_;
  std::string style_prompt_;
  std::wstring cache_dir_;
  std::wstring performance_hint_;
  std::uint32_t num_inference_steps_{1};
  double strength_{0.18};
  double guidance_scale_{1.0};
  std::filesystem::path temp_directory_;
  PROCESS_INFORMATION process_information_{};
  HANDLE worker_stdout_read_{nullptr};
  HANDLE worker_stdin_write_{nullptr};
  bool initialized_{false};
};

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
    state_.backend_kind = std::string(kBackendBypass);
    state_.accelerator_device = "none";
    state_.artifact_kind = std::string(kArtifactNone);
    state_.render_mode = std::string(kPipelineBypass);
    state_.style_prompt_mode = std::string(kStylePromptNotApplicable);
    state_.style_prompt_applied = false;
    if (state_.fallback_reason.empty()) {
      state_.fallback_reason = "texture_readback_failed";
    }
    return true;
  }

  const std::uint32_t internal_width =
    active_profile_.internal_width == 0 ? source_image.width : active_profile_.internal_width;
  const std::uint32_t internal_height =
    active_profile_.internal_height == 0 ? source_image.height : active_profile_.internal_height;
  const bool diagnostic_profile = state_.render_mode == "diagnostic_remaster";
  const CpuImage internal_input = diagnostic_profile
                                    ? source_image
                                    : resizeImage(source_image, internal_width, internal_height);
  CpuImage internal_output;
  std::string error;
  if (!processor_->process(internal_input, internal_output, error)) {
    output_frame = input_frame;
    state_.ai_active = false;
    state_.active_provider = std::string(kProviderBypass);
    state_.backend_kind = std::string(kBackendBypass);
    state_.accelerator_device = "none";
    state_.artifact_kind = std::string(kArtifactNone);
    state_.render_mode = std::string(kPipelineBypass);
    state_.fallback_reason = error;
    state_.style_prompt_mode = std::string(kStylePromptNotApplicable);
    state_.style_prompt_applied = false;
    processor_.reset();
    return true;
  }

  const CpuImage upscaled_output =
    (internal_output.width == source_image.width && internal_output.height == source_image.height)
      ? internal_output
      : resizeImage(internal_output, source_image.width, source_image.height);
  if (!uploadCpuImageToTexture(upscaled_output, output_frame)) {
    output_frame = input_frame;
    state_.ai_active = false;
    state_.active_provider = std::string(kProviderBypass);
    state_.backend_kind = std::string(kBackendBypass);
    state_.accelerator_device = "none";
    state_.artifact_kind = std::string(kArtifactNone);
    state_.render_mode = std::string(kPipelineBypass);
    state_.fallback_reason = "texture_upload_failed";
    state_.style_prompt_mode = std::string(kStylePromptNotApplicable);
    state_.style_prompt_applied = false;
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
  active_backend_profile_ = resolveAcceleratorBackendProfile(active_profile_);
  std::string fallback_reason;
  if (!prepareProcessor(active_profile_, state_.requested_provider, fallback_reason)) {
    return initializeBypassMode(fallback_reason.empty() ? "processor_init_failed" : fallback_reason);
  }

  state_.active_provider = processor_->activeProvider();
  state_.model_id = processor_->modelId();
  state_.backend_kind = processor_->backendKind();
  state_.accelerator_device = processor_->acceleratorDevice();
  state_.artifact_kind = processor_->artifactKind();
  state_.render_mode = state_.backend_kind == kBackendDiagnostic
                         ? "diagnostic_remaster"
                         : (state_.backend_kind == kBackendOpenVinoGenAi ? "openvino_image2image" : "onnx_inference");
  state_.fallback_reason = fallback_reason;
  state_.style_prompt_mode = processor_->stylePromptMode();
  state_.style_prompt_applied = state_.style_prompt_mode == kStylePromptApplied;
  state_.ai_active = true;
  log("backend_kind=" + state_.backend_kind);
  log("accelerator_device=" + state_.accelerator_device);
  log("artifact_kind=" + state_.artifact_kind);
  log("style_prompt_mode=" + state_.style_prompt_mode);
  return true;
}

bool AiPipeline::initializeBaselineMode() {
  state_.active_provider = std::string(kProviderBaseline);
  state_.model_id = "none";
  state_.backend_kind = std::string(kBackendBaseline);
  state_.accelerator_device = "baseline";
  state_.artifact_kind = std::string(kArtifactNone);
  state_.render_mode = "baseline";
  state_.fallback_reason.clear();
  state_.style_prompt_mode = std::string(kStylePromptNotApplicable);
  state_.style_prompt_applied = false;
  state_.ai_active = false;
  return true;
}

bool AiPipeline::initializeBypassMode(const std::string& reason) {
  state_.active_provider = std::string(kProviderBypass);
  state_.model_id = "none";
  state_.backend_kind = std::string(kBackendBypass);
  state_.accelerator_device = "none";
  state_.artifact_kind = std::string(kArtifactNone);
  state_.render_mode = "bypass";
  state_.fallback_reason = reason;
  state_.style_prompt_mode = std::string(kStylePromptNotApplicable);
  state_.style_prompt_applied = false;
  state_.ai_active = false;
  processor_.reset();
  return true;
}

bool AiPipeline::ensureProfilesLoaded() {
  resolved_config_path_ = config_.inference_config_path.empty()
                            ? default_inference_config_path().wstring()
                            : config_.inference_config_path;
  resolved_accelerator_config_path_ = config_.accelerator_config_path.empty()
                                        ? default_accelerator_config_path().wstring()
                                        : config_.accelerator_config_path;
  if (!std::filesystem::exists(resolved_config_path_)) {
    return false;
  }

  profiles_ = config::LoadInferenceProfiles(resolved_config_path_);
  if (profiles_.empty()) {
    return false;
  }

  if (std::filesystem::exists(resolved_accelerator_config_path_)) {
    accelerator_profiles_ = config::LoadAcceleratorBackendProfiles(resolved_accelerator_config_path_);
  } else {
    accelerator_profiles_.clear();
  }

  return true;
}

config::AcceleratorBackendProfile AiPipeline::resolveAcceleratorBackendProfile(
  const config::InferenceProfile& profile) const {
  if (!profile.accelerator_backend_id.empty()) {
    if (const auto* configured =
          config::FindAcceleratorBackendProfileById(accelerator_profiles_, profile.accelerator_backend_id);
        configured != nullptr) {
      return *configured;
    }
  }

  config::AcceleratorBackendProfile fallback_profile;
  fallback_profile.backend_id = first_non_empty(profile.accelerator_backend_id, L"fallback-backend");
  fallback_profile.backend_kind = profile.preferred_provider.empty() ? std::string(kBackendCpu) : profile.preferred_provider;
  fallback_profile.device_preference = widen_ascii(fallback_profile.backend_kind);
  fallback_profile.artifact_kind = starts_with_stub(profile.model_path)
                                     ? std::string(kArtifactProceduralFilter)
                                     : std::string(kArtifactOnnx);
  fallback_profile.artifact_path = profile.model_path;
  fallback_profile.style_prompt_mode = starts_with_stub(profile.model_path)
                                         ? std::string(kStylePromptRecordedOnly)
                                         : std::string(kStylePromptApplied);
  return fallback_profile;
}

bool AiPipeline::prepareProcessor(
  const config::InferenceProfile& profile,
  std::string_view requested_provider,
  std::string& fallback_reason) {
  processor_.reset();
  active_backend_profile_ = resolveAcceleratorBackendProfile(profile);

  const std::wstring artifact_path = expand_environment_strings(
    active_backend_profile_.artifact_path.empty() ? profile.model_path : active_backend_profile_.artifact_path);
  const auto artifact_path_utf8 = normalize_ascii(to_utf8(artifact_path));
  const auto backend_kind = normalize_ascii(active_backend_profile_.backend_kind);
  const auto artifact_kind = active_backend_profile_.artifact_kind.empty()
                               ? std::string(kArtifactOnnx)
                               : normalize_ascii(active_backend_profile_.artifact_kind);
  const bool pipeline_dir_artifact = artifact_kind == kArtifactPipelineDir;
  const bool openvino_genai_backend = backend_kind == kBackendOpenVinoGenAi || pipeline_dir_artifact;
  const auto style_prompt_mode = active_backend_profile_.style_prompt_mode.empty()
                                   ? std::string(kStylePromptRecordedOnly)
                                   : normalize_ascii(active_backend_profile_.style_prompt_mode);
  const auto accelerator_device = to_utf8(expand_environment_strings(
    active_backend_profile_.device_preference.empty() ? widen_ascii(std::string(requested_provider))
                                                      : active_backend_profile_.device_preference));
  const auto text_encode_device = resolve_stage_device(
    active_backend_profile_.text_encode_device,
    accelerator_device.empty() ? std::string_view("AUTO:NPU,GPU,CPU") : std::string_view(accelerator_device));
  const auto denoise_device = resolve_stage_device(
    active_backend_profile_.denoise_device,
    accelerator_device.empty() ? std::string_view("AUTO:NPU,GPU,CPU") : std::string_view(accelerator_device));
  const auto vae_device = resolve_stage_device(
    active_backend_profile_.vae_device,
    accelerator_device.empty() ? std::string_view("AUTO:NPU,GPU,CPU") : std::string_view(accelerator_device));
  const std::wstring load_config_json = expand_environment_strings(active_backend_profile_.load_config_json);
  const std::wstring cache_dir = expand_environment_strings(active_backend_profile_.cache_dir);

  if (artifact_path.empty()) {
    fallback_reason = pipeline_dir_artifact ? "pipeline_dir_missing" : "model_path_missing";
    return false;
  }

  std::string preferred_provider = normalize_ascii(std::string(requested_provider));
  if (preferred_provider == kProviderAuto) {
    if (backend_kind == kBackendOpenVino || backend_kind == kBackendOpenVinoGenAi) {
      preferred_provider = std::string(kProviderOpenVino);
    } else if (backend_kind == kBackendDirectMl) {
      preferred_provider = std::string(kProviderDirectMl);
    } else if (backend_kind == kBackendTensorRt) {
      preferred_provider = std::string(kProviderTensorRt);
    } else {
      preferred_provider = profile.preferred_provider.empty() ? std::string(kProviderCpu) : profile.preferred_provider;
    }
  }

  auto create_diagnostic_processor = [&]() -> bool {
    if (!artifact_path_utf8.starts_with("stub://") && backend_kind != kBackendDiagnostic) {
      fallback_reason = "diagnostic_artifact_missing_stub";
      return false;
    }

    processor_ = std::make_unique<DiagnosticRemasterProcessor>(
      profile.model_id.empty() ? std::string("diagnostic-fixed-remaster") : profile.model_id,
      accelerator_device.empty() ? "cpu" : accelerator_device,
      artifact_kind.empty() ? std::string(kArtifactProceduralFilter) : artifact_kind,
      style_prompt_mode.empty() ? std::string(kStylePromptRecordedOnly) : style_prompt_mode);
    return true;
  };

  auto create_ort_processor = [&](std::string provider_name,
                                  std::string processor_backend_kind,
                                  std::string processor_accelerator_device) -> bool {
    if (pipeline_dir_artifact) {
      fallback_reason = "pipeline_dir_requires_openvino_genai";
      return false;
    }
    if (artifact_path_utf8.starts_with("stub://")) {
      fallback_reason = "diagnostic_backend_requested";
      return false;
    }

    if (!std::filesystem::exists(artifact_path)) {
      fallback_reason = "model_file_missing";
      return false;
    }

#if DEFGAME_HAS_ONNXRUNTIME
    auto ort_processor = std::make_unique<OrtImageProcessor>(
      artifact_path,
      profile.model_id.empty() ? std::string("external-onnx-model") : profile.model_id,
      std::move(provider_name),
      std::move(processor_backend_kind),
      std::move(processor_accelerator_device),
      artifact_kind.empty() ? std::string(kArtifactOnnx) : artifact_kind,
      style_prompt_mode.empty() ? std::string(kStylePromptRecordedOnly) : style_prompt_mode,
      load_config_json,
      cache_dir);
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
    (void)processor_backend_kind;
    (void)processor_accelerator_device;
    fallback_reason = "onnxruntime_not_enabled";
    return false;
#endif
  };

  auto create_openvino_genai_processor = [&](std::string processor_accelerator_device,
                                             std::string processor_text_encode_device,
                                             std::string processor_denoise_device,
                                             std::string processor_vae_device) -> bool {
    if (artifact_path_utf8.starts_with("stub://")) {
      fallback_reason = "diagnostic_backend_requested";
      return false;
    }
    if (!std::filesystem::exists(artifact_path)) {
      fallback_reason = "pipeline_dir_missing";
      return false;
    }
    if (!std::filesystem::is_directory(artifact_path)) {
      fallback_reason = "pipeline_dir_not_directory";
      return false;
    }

    auto openvino_processor = std::make_unique<OpenVinoGenAiImageProcessor>(
      std::filesystem::path(artifact_path),
      profile.model_id.empty() ? std::string("openvino-image2image-pipeline") : profile.model_id,
      processor_accelerator_device.empty() ? std::string("AUTO:NPU,GPU,CPU") : std::move(processor_accelerator_device),
      std::move(processor_text_encode_device),
      std::move(processor_denoise_device),
      std::move(processor_vae_device),
      artifact_kind.empty() ? std::string(kArtifactPipelineDir) : artifact_kind,
      style_prompt_mode.empty() ? std::string(kStylePromptApplied) : style_prompt_mode,
      config_.style_prompt,
      cache_dir,
      active_backend_profile_.performance_hint,
      active_backend_profile_.num_inference_steps,
      active_backend_profile_.strength,
      active_backend_profile_.guidance_scale);
    std::string openvino_error;
    if (!openvino_processor->initialize(openvino_error)) {
      fallback_reason = openvino_error;
      return false;
    }
    processor_ = std::move(openvino_processor);
    return true;
  };

  auto create_cpu_processor = [&]() -> bool {
    if (backend_kind == kBackendDiagnostic || artifact_path_utf8.starts_with("stub://")) {
      return create_diagnostic_processor();
    }
    if (openvino_genai_backend) {
      return create_openvino_genai_processor("CPU", "CPU", "CPU", "CPU");
    }

    return create_ort_processor(std::string(kProviderCpu), std::string(kBackendCpu), "cpu");
  };

  auto create_openvino_processor = [&]() -> bool {
    if (backend_kind == kBackendDiagnostic || artifact_path_utf8.starts_with("stub://")) {
      fallback_reason = "diagnostic_backend_requested";
      return false;
    }
    if (openvino_genai_backend) {
      return create_openvino_genai_processor(
        accelerator_device.empty() ? "AUTO:NPU,GPU,CPU" : accelerator_device,
        text_encode_device,
        denoise_device,
        vae_device);
    }

#if DEFGAME_HAS_ONNXRUNTIME
    return create_ort_processor(
      std::string(kProviderOpenVino),
      std::string(kBackendOpenVino),
      accelerator_device.empty() ? "AUTO:NPU,GPU,CPU" : accelerator_device);
#else
    fallback_reason = "onnxruntime_not_enabled";
    return false;
#endif
  };

  auto create_tensorrt_processor = [&]() -> bool {
    if (backend_kind == kBackendDiagnostic || artifact_path_utf8.starts_with("stub://")) {
      fallback_reason = "diagnostic_backend_requested";
      return false;
    }

#if DEFGAME_HAS_ONNXRUNTIME
    return create_ort_processor(std::string(kProviderTensorRt), std::string(kBackendTensorRt), "gpu");
#else
    fallback_reason = "onnxruntime_not_enabled";
    return false;
#endif
  };

  auto create_directml_processor = [&]() -> bool {
    fallback_reason = "directml_provider_not_built";
    return false;
  };

  if (preferred_provider == kProviderCpu) {
    return create_cpu_processor();
  }

  if (preferred_provider == kProviderOpenVino) {
    if (create_openvino_processor()) {
      return true;
    }
    const bool can_cpu_fallback =
      profile.allow_cpu_fallback || normalize_ascii(profile.fallback_provider) == kProviderCpu;
    if (!can_cpu_fallback) {
      return false;
    }
    const std::string openvino_error = fallback_reason;
    if (create_cpu_processor()) {
      fallback_reason = openvino_error;
      return true;
    }
    return false;
  }

  if (preferred_provider == kProviderDirectMl) {
    if (create_directml_processor()) {
      return true;
    }
    const bool can_cpu_fallback =
      profile.allow_cpu_fallback || normalize_ascii(profile.fallback_provider) == kProviderCpu;
    if (!can_cpu_fallback) {
      return false;
    }
    const std::string directml_error = fallback_reason;
    if (create_cpu_processor()) {
      fallback_reason = directml_error;
      return true;
    }
    return false;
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
    const std::string tensorrt_error = fallback_reason;
    if (create_cpu_processor()) {
      fallback_reason = tensorrt_error;
      return true;
    }
    return false;
  }

  if (backend_kind == kBackendDiagnostic) {
    return create_diagnostic_processor();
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

  for (std::uint32_t y = 0; y < height; ++y) {
    const float source_y = (static_cast<float>(y) + 0.5f) * static_cast<float>(source.height) /
                             static_cast<float>(height) -
                           0.5f;
    const std::uint32_t y0 = static_cast<std::uint32_t>(
      std::clamp(static_cast<int>(std::floor(source_y)), 0, static_cast<int>(source.height) - 1));
    const std::uint32_t y1 = std::min(y0 + 1, source.height - 1);
    const float fy = std::clamp(source_y - std::floor(source_y), 0.0f, 1.0f);
    for (std::uint32_t x = 0; x < width; ++x) {
      const float source_x = (static_cast<float>(x) + 0.5f) * static_cast<float>(source.width) /
                               static_cast<float>(width) -
                             0.5f;
      const std::uint32_t x0 = static_cast<std::uint32_t>(
        std::clamp(static_cast<int>(std::floor(source_x)), 0, static_cast<int>(source.width) - 1));
      const std::uint32_t x1 = std::min(x0 + 1, source.width - 1);
      const float fx = std::clamp(source_x - std::floor(source_x), 0.0f, 1.0f);
      const std::size_t destination_offset = (static_cast<std::size_t>(y) * width + x) * 4;
      for (std::size_t channel = 0; channel < 4; ++channel) {
        const std::size_t offset00 = (static_cast<std::size_t>(y0) * source.width + x0) * 4 + channel;
        const std::size_t offset10 = (static_cast<std::size_t>(y0) * source.width + x1) * 4 + channel;
        const std::size_t offset01 = (static_cast<std::size_t>(y1) * source.width + x0) * 4 + channel;
        const std::size_t offset11 = (static_cast<std::size_t>(y1) * source.width + x1) * 4 + channel;
        const float top = static_cast<float>(source.pixels[offset00]) * (1.0f - fx) +
                          static_cast<float>(source.pixels[offset10]) * fx;
        const float bottom = static_cast<float>(source.pixels[offset01]) * (1.0f - fx) +
                             static_cast<float>(source.pixels[offset11]) * fx;
        resized.pixels[destination_offset + channel] = clamp_u8(top * (1.0f - fy) + bottom * fy);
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
