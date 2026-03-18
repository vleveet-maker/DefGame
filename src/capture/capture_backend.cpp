#include "capture/capture_backend.h"

#include <Windows.Graphics.Capture.Interop.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include <dxgi1_2.h>
#include <dxgi1_6.h>

namespace defgame::runtime::capture {

namespace {

using Microsoft::WRL::ComPtr;

#ifndef PW_RENDERFULLCONTENT
#define PW_RENDERFULLCONTENT 0x00000002
#endif

struct WindowSearchState {
  DWORD target_pid{0};
  HWND best_window{nullptr};
  std::int64_t best_area{0};
};

bool is_window_capture_candidate(HWND window_handle, DWORD target_pid) {
  DWORD process_id = 0;
  GetWindowThreadProcessId(window_handle, &process_id);
  if (target_pid != 0 && process_id != target_pid) {
    return false;
  }
  if (!IsWindowVisible(window_handle) || IsIconic(window_handle)) {
    return false;
  }

  RECT window_rect{};
  if (!GetWindowRect(window_handle, &window_rect)) {
    return false;
  }

  return window_rect.right > window_rect.left && window_rect.bottom > window_rect.top;
}

BOOL CALLBACK enumerate_windows_for_pid(HWND window_handle, LPARAM lparam) {
  auto* state = reinterpret_cast<WindowSearchState*>(lparam);
  if (state == nullptr || !is_window_capture_candidate(window_handle, state->target_pid)) {
    return TRUE;
  }

  RECT window_rect{};
  GetWindowRect(window_handle, &window_rect);
  const auto area = static_cast<std::int64_t>(window_rect.right - window_rect.left) *
                    static_cast<std::int64_t>(window_rect.bottom - window_rect.top);
  const bool unowned_window = GetWindow(window_handle, GW_OWNER) == nullptr;
  const auto scored_area = unowned_window ? area + (1LL << 40) : area;
  if (scored_area > state->best_area) {
    state->best_area = scored_area;
    state->best_window = window_handle;
  }

  return TRUE;
}

HWND find_best_window_for_pid(DWORD target_pid) {
  if (target_pid == 0) {
    return nullptr;
  }

  WindowSearchState state{};
  state.target_pid = target_pid;
  EnumWindows(enumerate_windows_for_pid, reinterpret_cast<LPARAM>(&state));
  return state.best_window;
}

class SyntheticFrameGenerator {
public:
  bool initialize(ID3D11Device* device, std::uint32_t width, std::uint32_t height) {
    device_ = device;
    width_ = width;
    height_ = height;
    return ensure_texture();
  }

  bool update(FramePacket& frame) {
    if (!ensure_texture()) {
      return false;
    }

    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width_) * height_);
    for (std::uint32_t y = 0; y < height_; ++y) {
      for (std::uint32_t x = 0; x < width_; ++x) {
        const auto red = static_cast<std::uint8_t>((x + frame_counter_ * 3U) % 255U);
        const auto green = static_cast<std::uint8_t>((y + frame_counter_ * 5U) % 255U);
        const auto blue = static_cast<std::uint8_t>(((x + y) / 2U + frame_counter_ * 7U) % 255U);
        pixels[static_cast<std::size_t>(y) * width_ + x] =
          (0xffU << 24U) | (static_cast<std::uint32_t>(red) << 16U) |
          (static_cast<std::uint32_t>(green) << 8U) | static_cast<std::uint32_t>(blue);
      }
    }

    ComPtr<ID3D11DeviceContext> context;
    device_->GetImmediateContext(&context);
    context->UpdateSubresource(texture_.Get(), 0, nullptr, pixels.data(), width_ * sizeof(std::uint32_t), 0);

    frame.texture = texture_;
    frame.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    frame.width = width_;
    frame.height = height_;
    frame.rotated = false;
    ++frame_counter_;
    return true;
  }

private:
  bool ensure_texture() {
    if (texture_) {
      return true;
    }

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width_;
    desc.Height = height_;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    return SUCCEEDED(device_->CreateTexture2D(&desc, nullptr, &texture_));
  }

  ComPtr<ID3D11Device> device_;
  ComPtr<ID3D11Texture2D> texture_;
  std::uint32_t width_{1280};
  std::uint32_t height_{720};
  std::uint64_t frame_counter_{0};
};

class WindowCaptureBackend final : public ICaptureBackend {
public:
  ~WindowCaptureBackend() override {
    shutdown();
  }

  bool initialize(const CaptureContext& context, std::string& reason) override {
    context_ = context;
    device_ = context.device;
    context_device_ = context.device_context;
    target_window_ = context.capture_target_window;
    target_pid_ = context.capture_target_pid;

    if (context.source != "game-window") {
      reason = "window_source_not_requested";
      return false;
    }
    if (target_window_ == nullptr && target_pid_ == 0U) {
      reason = "window_capture_target_missing";
      return false;
    }

    if (resolve_target_window(1U)) {
      reason = "window_capture_ready";
    } else {
      reason = "window_capture_waiting_for_target";
    }
    return true;
  }

  bool tryAcquireFrame(FramePacket& frame, std::uint32_t timeout_ms) override {
    if (!resolve_target_window(timeout_ms)) {
      return false;
    }

    RECT window_rect{};
    if (!GetWindowRect(target_window_, &window_rect)) {
      return false;
    }

    const auto width = static_cast<std::uint32_t>(window_rect.right - window_rect.left);
    const auto height = static_cast<std::uint32_t>(window_rect.bottom - window_rect.top);
    if (width == 0U || height == 0U) {
      return false;
    }
    if (!ensure_surfaces(width, height)) {
      return false;
    }

    HDC window_dc = GetWindowDC(target_window_);
    if (window_dc == nullptr) {
      return false;
    }

    const bool print_window_ok = PrintWindow(target_window_, memory_dc_, PW_RENDERFULLCONTENT) == TRUE;
    const bool bitblt_ok =
      print_window_ok || BitBlt(memory_dc_, 0, 0, static_cast<int>(width), static_cast<int>(height), window_dc, 0, 0,
                                SRCCOPY | CAPTUREBLT) == TRUE;
    ReleaseDC(target_window_, window_dc);
    if (!bitblt_ok) {
      return false;
    }

    GdiFlush();
    context_device_->UpdateSubresource(
      texture_.Get(),
      0,
      nullptr,
      pixel_data_,
      static_cast<UINT>(width * sizeof(std::uint32_t)),
      0);

    frame.texture = texture_;
    frame.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    frame.width = width;
    frame.height = height;
    frame.rotated = false;
    return true;
  }

  void shutdown() override {
    texture_.Reset();
    release_bitmap();
    target_window_ = nullptr;
  }

  CaptureBackendKind kind() const override {
    return CaptureBackendKind::Window;
  }

private:
  bool resolve_target_window(std::uint32_t timeout_ms) {
    if (target_window_ != nullptr && is_window_capture_candidate(target_window_, target_pid_)) {
      return true;
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    do {
      target_window_ = find_best_window_for_pid(target_pid_);
      if (target_window_ != nullptr) {
        return true;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    } while (std::chrono::steady_clock::now() < deadline);

    return false;
  }

  bool ensure_surfaces(std::uint32_t width, std::uint32_t height) {
    if (texture_ != nullptr && cached_desc_.Width == width && cached_desc_.Height == height && memory_dc_ != nullptr &&
        dib_bitmap_ != nullptr && pixel_data_ != nullptr) {
      return true;
    }

    release_bitmap();
    texture_.Reset();

    cached_desc_ = {};
    cached_desc_.Width = width;
    cached_desc_.Height = height;
    cached_desc_.MipLevels = 1;
    cached_desc_.ArraySize = 1;
    cached_desc_.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    cached_desc_.SampleDesc.Count = 1;
    cached_desc_.Usage = D3D11_USAGE_DEFAULT;
    cached_desc_.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(device_->CreateTexture2D(&cached_desc_, nullptr, &texture_))) {
      return false;
    }

    memory_dc_ = CreateCompatibleDC(nullptr);
    if (memory_dc_ == nullptr) {
      release_bitmap();
      return false;
    }

    BITMAPINFO bitmap_info{};
    bitmap_info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmap_info.bmiHeader.biWidth = static_cast<LONG>(width);
    bitmap_info.bmiHeader.biHeight = -static_cast<LONG>(height);
    bitmap_info.bmiHeader.biPlanes = 1;
    bitmap_info.bmiHeader.biBitCount = 32;
    bitmap_info.bmiHeader.biCompression = BI_RGB;
    dib_bitmap_ = CreateDIBSection(memory_dc_, &bitmap_info, DIB_RGB_COLORS, &pixel_data_, nullptr, 0);
    if (dib_bitmap_ == nullptr || pixel_data_ == nullptr) {
      release_bitmap();
      return false;
    }

    selected_bitmap_ = SelectObject(memory_dc_, dib_bitmap_);
    return selected_bitmap_ != nullptr && selected_bitmap_ != HGDI_ERROR;
  }

  void release_bitmap() {
    if (memory_dc_ != nullptr && selected_bitmap_ != nullptr && selected_bitmap_ != HGDI_ERROR) {
      SelectObject(memory_dc_, selected_bitmap_);
      selected_bitmap_ = nullptr;
    }
    if (dib_bitmap_ != nullptr) {
      DeleteObject(dib_bitmap_);
      dib_bitmap_ = nullptr;
    }
    if (memory_dc_ != nullptr) {
      DeleteDC(memory_dc_);
      memory_dc_ = nullptr;
    }
    pixel_data_ = nullptr;
  }

  CaptureContext context_{};
  ComPtr<ID3D11Device> device_;
  ComPtr<ID3D11DeviceContext> context_device_;
  ComPtr<ID3D11Texture2D> texture_;
  D3D11_TEXTURE2D_DESC cached_desc_{};
  HWND target_window_{nullptr};
  DWORD target_pid_{0};
  HDC memory_dc_{nullptr};
  HBITMAP dib_bitmap_{nullptr};
  HGDIOBJ selected_bitmap_{nullptr};
  void* pixel_data_{nullptr};
};

class WgcCaptureBackend final : public ICaptureBackend {
public:
  bool initialize(const CaptureContext& context, std::string& reason) override {
    context_ = context;

    if (context.source == "test-window") {
      synthetic_mode_ = synthetic_generator_.initialize(context.device, context.synthetic_width, context.synthetic_height);
      reason = synthetic_mode_ ? "wgc_synthetic_test_window" : "wgc_synthetic_init_failed";
      return synthetic_mode_;
    }

    // Desktop interop path reference: IGraphicsCaptureItemInterop::CreateForWindow /
    // IGraphicsCaptureItemInterop::CreateForMonitor plus Direct3D11CaptureFramePool and GraphicsCaptureSession.
    // The real WGC desktop path will be fleshed out on machines where interactive capture is required.
    reason = "wgc_desktop_path_not_ready";
    return false;
  }

  bool tryAcquireFrame(FramePacket& frame, std::uint32_t /*timeout_ms*/) override {
    if (!synthetic_mode_) {
      return false;
    }
    return synthetic_generator_.update(frame);
  }

  void shutdown() override {
    synthetic_mode_ = false;
  }

  CaptureBackendKind kind() const override {
    return CaptureBackendKind::Wgc;
  }

private:
  CaptureContext context_{};
  SyntheticFrameGenerator synthetic_generator_{};
  bool synthetic_mode_{false};
};

class DxgiDuplicationCaptureBackend final : public ICaptureBackend {
public:
  bool initialize(const CaptureContext& context, std::string& reason) override {
    context_ = context;
    device_ = context.device;
    context_device_ = context.device_context;

    if (context.source == "test-window") {
      synthetic_mode_ = synthetic_generator_.initialize(context.device, context.synthetic_width, context.synthetic_height);
      reason = synthetic_mode_ ? "dxgi_synthetic_test_window" : "dxgi_synthetic_init_failed";
      return synthetic_mode_;
    }

    ComPtr<IDXGIDevice> dxgi_device;
    if (FAILED(device_.As(&dxgi_device))) {
      reason = "dxgi_device_query_failed";
      return false;
    }

    ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgi_device->GetAdapter(&adapter))) {
      reason = "dxgi_adapter_query_failed";
      return false;
    }

    ComPtr<IDXGIOutput> output;
    if (FAILED(adapter->EnumOutputs(0, &output))) {
      reason = "dxgi_output_query_failed";
      return false;
    }

    ComPtr<IDXGIOutput5> output5;
    if (FAILED(output.As(&output5))) {
      reason = "dxgi_output5_query_failed";
      return false;
    }

    constexpr DXGI_FORMAT supported_formats[] = {
      DXGI_FORMAT_B8G8R8A8_UNORM,
      DXGI_FORMAT_R8G8B8A8_UNORM,
    };

    if (FAILED(output5->DuplicateOutput1(
      device_.Get(),
      0,
      static_cast<UINT>(std::size(supported_formats)),
      supported_formats,
      &duplication_))) {
      reason = "DuplicateOutput1_failed";
      return false;
    }

    reason = "dxgi_duplication_ready";
    return true;
  }

  bool tryAcquireFrame(FramePacket& frame, std::uint32_t timeout_ms) override {
    if (synthetic_mode_) {
      return synthetic_generator_.update(frame);
    }

    if (!duplication_) {
      return false;
    }

    DXGI_OUTDUPL_FRAME_INFO frame_info{};
    ComPtr<IDXGIResource> resource;
    const HRESULT acquire = duplication_->AcquireNextFrame(timeout_ms, &frame_info, &resource);
    if (acquire == DXGI_ERROR_WAIT_TIMEOUT) {
      return false;
    }
    if (FAILED(acquire)) {
      return false;
    }

    ComPtr<ID3D11Texture2D> source_texture;
    const HRESULT texture_hr = resource.As(&source_texture);
    if (FAILED(texture_hr)) {
      duplication_->ReleaseFrame();
      return false;
    }

    D3D11_TEXTURE2D_DESC source_desc{};
    source_texture->GetDesc(&source_desc);
    if (!staging_copy_ ||
        cached_desc_.Width != source_desc.Width ||
        cached_desc_.Height != source_desc.Height ||
        cached_desc_.Format != source_desc.Format) {
      cached_desc_ = source_desc;
      cached_desc_.BindFlags = D3D11_BIND_SHADER_RESOURCE;
      cached_desc_.Usage = D3D11_USAGE_DEFAULT;
      cached_desc_.CPUAccessFlags = 0;
      cached_desc_.MiscFlags = 0;
      if (FAILED(device_->CreateTexture2D(&cached_desc_, nullptr, &staging_copy_))) {
        duplication_->ReleaseFrame();
        return false;
      }
    }

    context_device_->CopyResource(staging_copy_.Get(), source_texture.Get());
    duplication_->ReleaseFrame();

    frame.texture = staging_copy_;
    frame.format = cached_desc_.Format;
    frame.width = cached_desc_.Width;
    frame.height = cached_desc_.Height;
    frame.rotated = false;
    return true;
  }

  void shutdown() override {
    if (duplication_) {
      duplication_->ReleaseFrame();
    }
    duplication_.Reset();
    staging_copy_.Reset();
    synthetic_mode_ = false;
  }

  CaptureBackendKind kind() const override {
    return CaptureBackendKind::DxgiDuplication;
  }

private:
  CaptureContext context_{};
  ComPtr<ID3D11Device> device_;
  ComPtr<ID3D11DeviceContext> context_device_;
  ComPtr<IDXGIOutputDuplication> duplication_;
  ComPtr<ID3D11Texture2D> staging_copy_;
  D3D11_TEXTURE2D_DESC cached_desc_{};
  SyntheticFrameGenerator synthetic_generator_{};
  bool synthetic_mode_{false};
};

}  // namespace

std::unique_ptr<ICaptureBackend> CreateCaptureBackend(CaptureBackendKind kind) {
  switch (kind) {
    case CaptureBackendKind::Window:
      return std::make_unique<WindowCaptureBackend>();
    case CaptureBackendKind::Wgc:
      return std::make_unique<WgcCaptureBackend>();
    case CaptureBackendKind::DxgiDuplication:
      return std::make_unique<DxgiDuplicationCaptureBackend>();
    case CaptureBackendKind::Auto:
      break;
  }
  return nullptr;
}

const char* ToString(CaptureBackendKind kind) {
  switch (kind) {
    case CaptureBackendKind::Auto:
      return "auto";
    case CaptureBackendKind::Window:
      return "window";
    case CaptureBackendKind::Wgc:
      return "wgc";
    case CaptureBackendKind::DxgiDuplication:
      return "dxgi";
  }
  return "unknown";
}

}  // namespace defgame::runtime::capture
