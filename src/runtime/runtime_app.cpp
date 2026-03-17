#include "runtime/runtime_app.h"

#include "capture/capture_backend.h"
#include "runtime/ai_pipeline.h"
#include "presentation/presenter.h"
#include "telemetry/frame_metrics.h"
#include "telemetry/metrics_overlay.h"

#include <chrono>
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
constexpr const char* kWindowTitle = "DefGame Baseline Output";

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

void write_report_json(
  const std::string& report_json_path,
  const telemetry::FrameMetricsSnapshot& snapshot,
  const std::string& backend,
  const std::string& source,
  const inference::PipelineState& pipeline_state) {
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
         << "  \"source\": \"" << source << "\",\n"
         << "  \"frame_count\": " << snapshot.frame_count << ",\n"
         << "  \"pipeline_mode\": \"" << pipeline_state.requested_mode << "\",\n"
         << "  \"provider\": \"" << pipeline_state.active_provider << "\",\n"
         << "  \"model_id\": \"" << pipeline_state.model_id << "\",\n"
         << "  \"fallback_reason\": \"" << pipeline_state.fallback_reason << "\",\n"
         << "  \"ai_active\": " << (pipeline_state.ai_active ? "true" : "false") << "\n"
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
  if (!presenter_->initialize(device_.Get(), window_handle_, 1280, 720)) {
    log("presenter_init_failed");
    return EXIT_FAILURE;
  }
  frame_metrics_ = std::make_unique<telemetry::FrameMetricsCollector>(120);
  metrics_overlay_ = std::make_unique<telemetry::MetricsOverlay>(L"DefGame Baseline Output");
  ai_pipeline_ = std::make_unique<inference::AiPipeline>(
    config_,
    device_.Get(),
    device_context_.Get(),
    [this](const std::string& message) { log(message); });
  if (!ai_pipeline_->initialize()) {
    log("ai_pipeline_init_failed");
    return EXIT_FAILURE;
  }

  log("session_file=" + to_utf8(config_.session_file_path));
  log("session_game_id=" + config_.game_id);
  log("session_profile_tier=" + config_.profile_tier);
  log("pipeline_mode=" + ai_pipeline_->state().requested_mode);
  log("active_provider=" + ai_pipeline_->state().active_provider);
  log("model_id=" + ai_pipeline_->state().model_id);
  log("fallback_reason=" + ai_pipeline_->state().fallback_reason);
  log(std::string("ai_active=") + (ai_pipeline_->state().ai_active ? "true" : "false"));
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

    capture::FramePacket present_frame;
    if (!ai_pipeline_->processFrame(frame, present_frame)) {
      present_frame = frame;
    }

    if (presenter_->presentFrame(present_frame.texture.Get(), present_frame.width, present_frame.height)) {
      ++presented_frames;
      if (measure_frame) {
        frame_metrics_->recordPresentSubmit(measured_frame_id);
        telemetry::RecordPresentStatsFromSwapChain(presenter_->swap_chain(), *frame_metrics_);
        const auto snapshot = frame_metrics_->snapshot();
        if (snapshot.latency_mode != active_latency_mode_) {
          active_latency_mode_ = snapshot.latency_mode;
          log("latency_mode=" + active_latency_mode_);
        }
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
    config_.source,
    ai_pipeline_->state());
  log("present_loop_frames=" + std::to_string(presented_frames));
  return EXIT_SUCCESS;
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

  RegisterClassA(&window_class);
  window_handle_ = CreateWindowExA(
    0,
    kWindowClassName,
    kWindowTitle,
    WS_OVERLAPPEDWINDOW,
    CW_USEDEFAULT,
    CW_USEDEFAULT,
    1280,
    720,
    nullptr,
    nullptr,
    instance,
    nullptr);

  if (window_handle_ == nullptr) {
    log("window_create_failed");
    return false;
  }

  ShowWindow(window_handle_, config_.benchmark_mode ? SW_HIDE : SW_SHOWNA);
  UpdateWindow(window_handle_);
  log("window_created");
  return true;
}

bool RuntimeApp::initialize_backend() {
  capture::CaptureContext context{
    .device = device_.Get(),
    .device_context = device_context_.Get(),
    .window_handle = window_handle_,
    .source = config_.source,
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
