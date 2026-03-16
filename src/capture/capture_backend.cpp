#include "capture/capture_backend.h"

#include <Windows.Graphics.Capture.Interop.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include <dxgi1_2.h>
#include <dxgi1_6.h>

namespace defgame::runtime::capture {

namespace {

using Microsoft::WRL::ComPtr;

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
    case CaptureBackendKind::Wgc:
      return "wgc";
    case CaptureBackendKind::DxgiDuplication:
      return "dxgi";
  }
  return "unknown";
}

}  // namespace defgame::runtime::capture
