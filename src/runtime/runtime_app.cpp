#include "runtime/runtime_app.h"

#include "capture/capture_backend.h"
#include "runtime/ai_pipeline.h"
#include "presentation/presenter.h"
#include "telemetry/frame_metrics.h"
#include "telemetry/metrics_overlay.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

#include <windows.h>

namespace defgame::runtime {

namespace {

using capture::CaptureBackendKind;

constexpr const char* kWindowClassName = "DefGameBaselineWindowClass";
constexpr const char* kWindowTitle = "DefGame Runtime";
constexpr std::string_view kPresentModeCompareVertical = "compare-vertical";
constexpr DWORD kRuntimeWindowStyle = WS_OVERLAPPEDWINDOW;
constexpr double kWindowContentScale = 0.40;
constexpr std::uint32_t kCompareMaxClientWidth = 420;
constexpr std::uint32_t kCompareMaxClientHeight = 680;
constexpr std::uint32_t kProcessedMaxClientWidth = 720;
constexpr std::uint32_t kProcessedMaxClientHeight = 420;
constexpr std::uint32_t kBootstrapCompareWidth = 360;
constexpr std::uint32_t kBootstrapCompareHeight = 560;
constexpr std::uint32_t kBootstrapProcessedWidth = 640;
constexpr std::uint32_t kBootstrapProcessedHeight = 360;

std::string normalize_ascii(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char character) {
    return static_cast<char>(std::tolower(character));
  });
  return value;
}

std::string next_lighter_profile(std::string_view profile_tier) {
  const auto normalized = normalize_ascii(std::string(profile_tier));
  if (normalized == "ultra") {
    return "high";
  }
  if (normalized == "high") {
    return "balanced";
  }
  if (normalized == "balanced") {
    return "safe";
  }
  return normalized.empty() ? "safe" : normalized;
}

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

std::wstring widen(std::string_view value) {
  return std::wstring(value.begin(), value.end());
}

std::wstring base_runtime_title_for(const inference::PipelineState& pipeline_state) {
  if (pipeline_state.backend_kind == "diagnostic_remaster" || pipeline_state.render_mode == "diagnostic_remaster") {
    return L"DefGame Diagnostic Remaster";
  }
  if (pipeline_state.backend_kind == "openvino") {
    return L"DefGame OpenVINO Output";
  }
  if (pipeline_state.backend_kind == "openvino_genai" || pipeline_state.render_mode == "openvino_image2image") {
    return L"DefGame OpenVINO Pipeline Output";
  }
  if (pipeline_state.backend_kind == "tensorrt") {
    return L"DefGame TensorRT Output";
  }
  if (pipeline_state.backend_kind == "directml") {
    return L"DefGame DirectML Output";
  }
  if (pipeline_state.backend_kind == "cpu") {
    return L"DefGame CPU ONNX Output";
  }
  if (pipeline_state.render_mode == "onnx_inference") {
    return L"DefGame AI Output";
  }
  if (pipeline_state.render_mode == "bypass") {
    return L"DefGame Bypass Output";
  }
  return L"DefGame Baseline Output";
}

std::wstring runtime_title_for(const inference::PipelineState& pipeline_state, std::string_view present_mode) {
  std::wstring title = base_runtime_title_for(pipeline_state);
  if (present_mode == kPresentModeCompareVertical) {
    title += L" | Original Top / Processed Bottom";
  }
  return title;
}

LRESULT CALLBACK baseline_wnd_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
    case WM_CLOSE:
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      return DefWindowProcA(hwnd, message, wparam, lparam);
  }
}

CaptureBackendKind parse_backend_kind(const std::string& backend) {
  if (backend == "wgc") {
    return CaptureBackendKind::Wgc;
  }
  if (backend == "dxgi") {
    return CaptureBackendKind::DxgiDuplication;
  }
  return CaptureBackendKind::Auto;
}

std::uint32_t window_dpi(HWND window_handle) {
  if (window_handle == nullptr) {
    return 96;
  }
  const UINT dpi = GetDpiForWindow(window_handle);
  return dpi == 0 ? 96U : static_cast<std::uint32_t>(dpi);
}

RECT adjusted_window_rect(std::uint32_t client_width, std::uint32_t client_height, std::uint32_t dpi) {
  RECT window_rect{
    0,
    0,
    static_cast<LONG>(client_width),
    static_cast<LONG>(client_height),
  };
  AdjustWindowRectExForDpi(&window_rect, kRuntimeWindowStyle, FALSE, 0, dpi == 0 ? 96U : dpi);
  return window_rect;
}

void write_report_json(
  const std::string& report_json_path,
  const telemetry::FrameMetricsSnapshot& snapshot,
  const std::string& backend,
  const RuntimeConfig& config,
  const inference::PipelineState& pipeline_state,
  std::string_view adaptive_runtime_event) {
  if (report_json_path.empty()) {
    return;
  }

  const std::filesystem::path output_path(report_json_path);
  if (output_path.has_parent_path()) {
    std::filesystem::create_directories(output_path.parent_path());
  }

  std::ofstream stream(output_path, std::ios::trunc);
  stream << std::fixed << std::setprecision(3);
  stream << "{\n"
         << "  \"fps_avg\": " << snapshot.fps_avg << ",\n"
         << "  \"fps_min\": " << snapshot.fps_min << ",\n"
         << "  \"frame_ms_p95\": " << snapshot.frame_ms_p95 << ",\n"
         << "  \"latency_ms_avg\": " << snapshot.latency_ms_avg << ",\n"
         << "  \"backend\": \"" << backend << "\",\n"
         << "  \"source\": \"" << config.source << "\",\n"
         << "  \"capture_target_pid\": " << config.capture_target_pid << ",\n"
         << "  \"frame_count\": " << snapshot.frame_count << ",\n"
         << "  \"present_mode\": \"" << config.present_mode << "\",\n"
         << "  \"pipeline_mode\": \"" << pipeline_state.requested_mode << "\",\n"
         << "  \"provider\": \"" << pipeline_state.active_provider << "\",\n"
         << "  \"model_id\": \"" << pipeline_state.model_id << "\",\n"
         << "  \"backend_kind\": \"" << pipeline_state.backend_kind << "\",\n"
         << "  \"accelerator_device\": \"" << pipeline_state.accelerator_device << "\",\n"
         << "  \"artifact_kind\": \"" << pipeline_state.artifact_kind << "\",\n"
         << "  \"render_mode\": \"" << pipeline_state.render_mode << "\",\n"
         << "  \"fallback_reason\": \"" << pipeline_state.fallback_reason << "\",\n"
         << "  \"style_prompt_mode\": \"" << pipeline_state.style_prompt_mode << "\",\n"
         << "  \"style_prompt_applied\": " << (pipeline_state.style_prompt_applied ? "true" : "false") << ",\n"
         << "  \"ai_active\": " << (pipeline_state.ai_active ? "true" : "false") << ",\n"
         << "  \"profile_tier\": \"" << config.profile_tier << "\",\n"
         << "  \"execution_lane\": \"" << config.execution_lane << "\",\n"
         << "  \"game_pace_class\": \"" << config.game_pace_class << "\",\n"
         << "  \"override_mode\": \"" << config.override_mode << "\",\n"
         << "  \"adaptive_reason\": \"" << config.adaptive_reason << "\",\n"
         << "  \"adaptive_source\": \"" << config.adaptive_source << "\",\n"
         << "  \"adaptive_target_min_fps\": " << config.adaptive_target_min_fps << ",\n"
         << "  \"adaptive_max_latency_ms\": " << config.adaptive_max_latency_ms << ",\n"
         << "  \"adaptive_runtime_event\": \"" << adaptive_runtime_event << "\"\n"
         << "}\n";
}

}  // namespace

RuntimeApp::RuntimeApp(RuntimeConfig config) : config_(std::move(config)) {}

RuntimeApp::~RuntimeApp() = default;

int RuntimeApp::run() {
  if (!create_device()) {
    return EXIT_FAILURE;
  }

  if (!create_window()) {
    return EXIT_FAILURE;
  }

  if (!initialize_backend()) {
    return EXIT_FAILURE;
  }

  presenter_ = std::make_unique<presentation::Presenter>();
  if (!presenter_->initialize(
        device_.Get(),
        window_handle_,
        config_.present_mode == kPresentModeCompareVertical ? kBootstrapCompareWidth : kBootstrapProcessedWidth,
        config_.present_mode == kPresentModeCompareVertical ? kBootstrapCompareHeight : kBootstrapProcessedHeight)) {
    log("presenter_init_failed");
    return EXIT_FAILURE;
  }
  frame_metrics_ = std::make_unique<telemetry::FrameMetricsCollector>(120);
  if (!initialize_ai_pipeline()) {
    return EXIT_FAILURE;
  }
  metrics_overlay_ = std::make_unique<telemetry::MetricsOverlay>(runtime_title_for(ai_pipeline_->state(), config_.present_mode));
  syncRuntimeTitle();

  log("session_file=" + to_utf8(config_.session_file_path));
  log("session_game_id=" + config_.game_id);
  log("session_profile_tier=" + config_.profile_tier);
  log("execution_lane=" + config_.execution_lane);
  log("game_pace_class=" + config_.game_pace_class);
  log("override_mode=" + config_.override_mode);
  log("adaptive_reason=" + config_.adaptive_reason);
  log("adaptive_source=" + config_.adaptive_source);
  log(std::string("allow_runtime_downgrade=") + (config_.allow_runtime_downgrade ? "true" : "false"));
  log("present_mode=" + config_.present_mode);
  log("capture_target_pid=" + std::to_string(config_.capture_target_pid));
  logPipelineState();
  log("runtime_ready");

  std::uint64_t presented_frames = 0;
  std::uint64_t measured_frame_id = 0;
  auto start = std::chrono::steady_clock::now();
  while (true) {
    MSG message{};
    while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) {
      if (message.message == WM_QUIT) {
        log("present_loop_frames=" + std::to_string(presented_frames));
        return EXIT_SUCCESS;
      }
      TranslateMessage(&message);
      DispatchMessageA(&message);
    }

    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now() - start);
    if (config_.duration_ms > 0 && elapsed.count() >= config_.duration_ms) {
      break;
    }

    const bool measure_frame = !config_.benchmark_mode || presented_frames >= config_.warmup_frames;
    if (measure_frame) {
      frame_metrics_->recordCaptureStart(measured_frame_id);
    }
    capture::FramePacket frame;
    if (!capture_backend_->tryAcquireFrame(frame, 16)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      continue;
    }
    maybeResizeWindowToContent(frame.width, frame.height);

    capture::FramePacket present_frame;
    if (!ai_pipeline_->processFrame(frame, present_frame)) {
      present_frame = frame;
    }

    if (presenter_->presentFrames(
          frame.texture.Get(),
          present_frame.texture.Get(),
          frame.width,
          frame.height,
          config_.present_mode)) {
      ++presented_frames;
      if (measure_frame) {
        frame_metrics_->recordPresentSubmit(measured_frame_id);
        telemetry::RecordPresentStatsFromSwapChain(presenter_->swap_chain(), *frame_metrics_);
        const auto snapshot = frame_metrics_->snapshot();
        if (snapshot.latency_mode != active_latency_mode_) {
          active_latency_mode_ = snapshot.latency_mode;
          log("latency_mode=" + active_latency_mode_);
        }
        maybeApplyAdaptiveTelemetry(snapshot);
        if (config_.metrics_overlay_enabled && !config_.benchmark_mode) {
          metrics_overlay_->maybeUpdate(window_handle_, active_backend_label_, snapshot);
        }
        ++measured_frame_id;
      }

      if (config_.benchmark_mode && config_.frame_limit > 0 && measured_frame_id >= config_.frame_limit) {
        break;
      }
    }
  }

  write_report_json(
    config_.report_json_path,
    frame_metrics_->snapshot(),
    active_backend_label_,
    config_,
    ai_pipeline_->state(),
    adaptive_runtime_event_);
  log("present_loop_frames=" + std::to_string(presented_frames));
  return EXIT_SUCCESS;
}

bool RuntimeApp::initialize_ai_pipeline() {
  ai_pipeline_ = std::make_unique<inference::AiPipeline>(
    config_,
    device_.Get(),
    device_context_.Get(),
    [this](const std::string& message) { log(message); });
  if (!ai_pipeline_->initialize()) {
    log("ai_pipeline_init_failed");
    return false;
  }
  return true;
}

bool RuntimeApp::applyAdaptiveDowngrade() {
  const std::string current_profile = normalize_ascii(config_.profile_tier.empty() ? "safe" : config_.profile_tier);
  const std::string lighter_profile = next_lighter_profile(current_profile);
  if (lighter_profile != current_profile) {
    config_.profile_tier = lighter_profile;
    adaptive_runtime_event_ = "downgraded_profile_to_" + lighter_profile;
  } else {
    config_.pipeline_mode = "bypass";
    config_.provider = "bypass";
    config_.profile_tier = "safe";
    adaptive_runtime_event_ = "downgraded_to_bypass";
  }

  adaptive_adjustment_applied_ = true;
  if (!initialize_ai_pipeline()) {
    config_.pipeline_mode = "bypass";
    config_.provider = "bypass";
    config_.profile_tier = "safe";
    adaptive_runtime_event_ = "downgraded_to_bypass_reinit";
    return initialize_ai_pipeline();
  }

  syncRuntimeTitle();
  log("adaptive_runtime_event=" + adaptive_runtime_event_);
  log("adaptive_profile_tier=" + config_.profile_tier);
  log("adaptive_provider=" + ai_pipeline_->state().active_provider);
  logPipelineState();
  return true;
}

void RuntimeApp::syncRuntimeTitle() {
  if (window_handle_ == nullptr || ai_pipeline_ == nullptr) {
    return;
  }

  const std::wstring title = runtime_title_for(ai_pipeline_->state(), config_.present_mode);
  SetWindowTextW(window_handle_, title.c_str());
  if (metrics_overlay_ != nullptr) {
    metrics_overlay_->setBaseTitle(title);
  }
}

void RuntimeApp::logPipelineState() const {
  if (ai_pipeline_ == nullptr) {
    return;
  }

  const auto& state = ai_pipeline_->state();
  log("pipeline_mode=" + state.requested_mode);
  log("active_provider=" + state.active_provider);
  log("model_id=" + state.model_id);
  log("backend_kind=" + state.backend_kind);
  log("accelerator_device=" + state.accelerator_device);
  log("artifact_kind=" + state.artifact_kind);
  log("render_mode=" + state.render_mode);
  log("fallback_reason=" + state.fallback_reason);
  log("style_prompt_mode=" + state.style_prompt_mode);
  log(std::string("style_prompt_applied=") + (state.style_prompt_applied ? "true" : "false"));
  if (state.style_prompt_mode == "recorded_only") {
    log("style_prompt_behavior=recorded_only");
  }
  log(std::string("ai_active=") + (state.ai_active ? "true" : "false"));
}

void RuntimeApp::maybeApplyAdaptiveTelemetry(const telemetry::FrameMetricsSnapshot& snapshot) {
  if (adaptive_adjustment_applied_ ||
      !config_.allow_runtime_downgrade ||
      ai_pipeline_ == nullptr ||
      !ai_pipeline_->state().ai_active ||
      normalize_ascii(config_.pipeline_mode) != "ai") {
    return;
  }

  const std::uint64_t required_samples = std::max<std::uint64_t>(
    10,
    config_.warmup_frames == 0 ? 10 : static_cast<std::uint64_t>(config_.warmup_frames));
  if (snapshot.frame_count < required_samples) {
    return;
  }

  const double target_min_fps = config_.adaptive_target_min_fps > 0.0 ? config_.adaptive_target_min_fps : 20.0;
  const double max_latency_ms = config_.adaptive_max_latency_ms > 0.0 ? config_.adaptive_max_latency_ms : 75.0;
  const double frame_p95_budget_ms = target_min_fps > 0.0 ? (1000.0 / target_min_fps) * 1.35 : 0.0;
  const bool misses_fps = snapshot.fps_avg > 0.0 && snapshot.fps_avg < target_min_fps;
  const bool misses_latency = snapshot.latency_ms_avg > max_latency_ms;
  const bool misses_frame_budget = frame_p95_budget_ms > 0.0 && snapshot.frame_ms_p95 > frame_p95_budget_ms;

  if (!misses_fps && !misses_latency && !misses_frame_budget) {
    return;
  }

  if (misses_fps) {
    log("adaptive_trigger=fps");
  } else if (misses_latency) {
    log("adaptive_trigger=latency");
  } else {
    log("adaptive_trigger=frame_p95");
  }

  (void)applyAdaptiveDowngrade();
}

bool RuntimeApp::create_device() {
  constexpr D3D_FEATURE_LEVEL requested_levels[] = {
    D3D_FEATURE_LEVEL_11_1,
    D3D_FEATURE_LEVEL_11_0,
    D3D_FEATURE_LEVEL_10_1,
  };
  constexpr D3D_FEATURE_LEVEL fallback_levels[] = {
    D3D_FEATURE_LEVEL_11_0,
    D3D_FEATURE_LEVEL_10_1,
    D3D_FEATURE_LEVEL_10_0,
  };
  D3D_FEATURE_LEVEL selected_level = D3D_FEATURE_LEVEL_11_0;

  UINT device_flags = 0;
#if defined(_DEBUG)
  device_flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

  auto try_create = [&](D3D_DRIVER_TYPE driver_type, UINT flags, const D3D_FEATURE_LEVEL* levels, UINT level_count) -> HRESULT {
    device_.Reset();
    device_context_.Reset();
    return D3D11CreateDevice(
      nullptr,
      driver_type,
      nullptr,
      flags,
      levels,
      level_count,
      D3D11_SDK_VERSION,
      &device_,
      &selected_level,
      &device_context_);
  };

  HRESULT hr = try_create(
    D3D_DRIVER_TYPE_HARDWARE,
    device_flags,
    requested_levels,
    static_cast<UINT>(std::size(requested_levels)));
  if (FAILED(hr) && (device_flags & D3D11_CREATE_DEVICE_DEBUG) != 0U) {
    hr = try_create(
      D3D_DRIVER_TYPE_HARDWARE,
      device_flags & ~D3D11_CREATE_DEVICE_DEBUG,
      requested_levels,
      static_cast<UINT>(std::size(requested_levels)));
  }
  if (FAILED(hr)) {
    hr = try_create(
      D3D_DRIVER_TYPE_HARDWARE,
      0,
      fallback_levels,
      static_cast<UINT>(std::size(fallback_levels)));
  }
  if (FAILED(hr)) {
    hr = try_create(
      D3D_DRIVER_TYPE_WARP,
      0,
      fallback_levels,
      static_cast<UINT>(std::size(fallback_levels)));
  }

  if (FAILED(hr)) {
    log("device_create_failed");
    return false;
  }

  log("device_created");
  return true;
}

bool RuntimeApp::create_window() {
  HINSTANCE instance = GetModuleHandleA(nullptr);

  WNDCLASSA window_class{};
  window_class.lpfnWndProc = baseline_wnd_proc;
  window_class.hInstance = instance;
  window_class.lpszClassName = kWindowClassName;
  window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);

  const bool compare_vertical = config_.present_mode == kPresentModeCompareVertical;
  const std::uint32_t client_width = compare_vertical ? kBootstrapCompareWidth : kBootstrapProcessedWidth;
  const std::uint32_t client_height = compare_vertical ? kBootstrapCompareHeight : kBootstrapProcessedHeight;
  const RECT window_rect = adjusted_window_rect(client_width, client_height, 96);
  const int window_width = window_rect.right - window_rect.left;
  const int window_height = window_rect.bottom - window_rect.top;
  RegisterClassA(&window_class);
  window_handle_ = CreateWindowExA(
    0,
    kWindowClassName,
    kWindowTitle,
    kRuntimeWindowStyle,
    CW_USEDEFAULT,
    CW_USEDEFAULT,
    window_width,
    window_height,
    nullptr,
    nullptr,
    instance,
    nullptr);

  if (window_handle_ == nullptr) {
    log("window_create_failed");
    return false;
  }

  const int show_mode = config_.benchmark_mode ? SW_HIDE : (config_.source == "game-window" ? SW_SHOW : SW_SHOWNA);
  ShowWindow(window_handle_, show_mode);
  UpdateWindow(window_handle_);
  if (!config_.benchmark_mode && config_.source == "game-window" && compare_vertical) {
    SetWindowPos(
      window_handle_,
      HWND_TOPMOST,
      0,
      0,
      0,
      0,
      SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
  }
  log("window_created");
  return true;
}

void RuntimeApp::maybeResizeWindowToContent(std::uint32_t frame_width, std::uint32_t frame_height) {
  if (window_size_adjusted_ || window_handle_ == nullptr || config_.benchmark_mode || frame_width == 0 || frame_height == 0) {
    return;
  }

  const bool compare_vertical = config_.present_mode == kPresentModeCompareVertical;
  const double output_width = static_cast<double>(frame_width);
  const double output_height = static_cast<double>(frame_height) * (compare_vertical ? 2.0 : 1.0);
  const double max_width = static_cast<double>(compare_vertical ? kCompareMaxClientWidth : kProcessedMaxClientWidth);
  const double max_height = static_cast<double>(compare_vertical ? kCompareMaxClientHeight : kProcessedMaxClientHeight);

  double scale = kWindowContentScale;
  scale = std::min(scale, max_width / output_width);
  scale = std::min(scale, max_height / output_height);
  scale = std::clamp(scale, 0.15, 1.0);

  const auto client_width = static_cast<std::uint32_t>(std::max(1.0, std::round(output_width * scale)));
  const auto client_height = static_cast<std::uint32_t>(std::max(1.0, std::round(output_height * scale)));
  const RECT window_rect = adjusted_window_rect(client_width, client_height, window_dpi(window_handle_));
  const int total_width = window_rect.right - window_rect.left;
  const int total_height = window_rect.bottom - window_rect.top;

  SetWindowPos(
    window_handle_,
    nullptr,
    0,
    0,
    total_width,
    total_height,
    SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER | SWP_FRAMECHANGED);
  window_size_adjusted_ = true;
}

bool RuntimeApp::initialize_backend() {
  capture::CaptureContext context{
    .device = device_.Get(),
    .device_context = device_context_.Get(),
    .window_handle = window_handle_,
    .source = config_.source,
    .capture_target_pid = config_.capture_target_pid,
    .synthetic_width = 1280,
    .synthetic_height = 720,
  };

  const auto requested_kind = parse_backend_kind(config_.backend);
  auto try_backend = [&](CaptureBackendKind kind, std::string& reason) -> bool {
    auto backend = capture::CreateCaptureBackend(kind);
    if (!backend) {
      reason = "backend_factory_failed";
      return false;
    }
    if (!backend->initialize(context, reason)) {
      return false;
    }
    capture_backend_ = std::move(backend);
    active_backend_label_ = capture::ToString(kind);
    log(std::string("backend_selected=") + capture::ToString(kind));
    log(std::string("backend_reason=") + reason);
    return true;
  };

  std::string reason;
  if (requested_kind == CaptureBackendKind::Auto) {
    if (context.source == "game-window" && try_backend(CaptureBackendKind::Window, reason)) {
      return true;
    }
    if (context.source == "game-window") {
      log(std::string("backend_attempt_failed=window:") + reason);
    }
    if (try_backend(CaptureBackendKind::Wgc, reason)) {
      return true;
    }
    log(std::string("backend_attempt_failed=wgc:") + reason);
    if (try_backend(CaptureBackendKind::DxgiDuplication, reason)) {
      return true;
    }
    log(std::string("backend_attempt_failed=dxgi:") + reason);
    return false;
  }

  if (!try_backend(requested_kind, reason)) {
    log(std::string("backend_attempt_failed=") + capture::ToString(requested_kind) + ":" + reason);
    return false;
  }

  return true;
}

void RuntimeApp::log(const std::string& message) const {
  std::cout << message << '\n';
}

}  // namespace defgame::runtime
