#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include <d3d11.h>
#include <dxgi1_5.h>
#include <wrl/client.h>

namespace defgame::runtime::capture {

enum class CaptureBackendKind {
  Auto,
  Window,
  Wgc,
  DxgiDuplication,
};

struct FramePacket {
  Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
  DXGI_FORMAT format{DXGI_FORMAT_UNKNOWN};
  std::uint32_t width{0};
  std::uint32_t height{0};
  bool rotated{false};
};

struct CaptureContext {
  ID3D11Device* device{nullptr};
  ID3D11DeviceContext* device_context{nullptr};
  HWND window_handle{nullptr};
  std::string source{"desktop"};
  std::uint32_t capture_target_pid{0};
  HWND capture_target_window{nullptr};
  std::uint32_t synthetic_width{1280};
  std::uint32_t synthetic_height{720};
};

class ICaptureBackend {
public:
  virtual ~ICaptureBackend() = default;

  [[nodiscard]] virtual bool initialize(const CaptureContext& context, std::string& reason) = 0;
  [[nodiscard]] virtual bool tryAcquireFrame(FramePacket& frame, std::uint32_t timeout_ms) = 0;
  virtual void shutdown() = 0;
  [[nodiscard]] virtual CaptureBackendKind kind() const = 0;
};

[[nodiscard]] std::unique_ptr<ICaptureBackend> CreateCaptureBackend(CaptureBackendKind kind);
[[nodiscard]] const char* ToString(CaptureBackendKind kind);

}  // namespace defgame::runtime::capture
