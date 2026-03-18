#pragma once

#include <cstdint>
#include <string_view>

#include <d3d11.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

namespace defgame::runtime::presentation {

class Presenter {
public:
  Presenter();
  ~Presenter();

  [[nodiscard]] bool initialize(ID3D11Device* device, HWND window_handle, std::uint32_t width, std::uint32_t height);
  [[nodiscard]] bool presentFrame(ID3D11Texture2D* source_texture, std::uint32_t width, std::uint32_t height);
  [[nodiscard]] bool presentFrames(
    ID3D11Texture2D* original_texture,
    ID3D11Texture2D* processed_texture,
    std::uint32_t width,
    std::uint32_t height,
    std::string_view present_mode);
  [[nodiscard]] IDXGISwapChain* swap_chain() const;
  void shutdown();

private:
  [[nodiscard]] bool ensure_swap_chain(std::uint32_t width, std::uint32_t height);

  HWND window_handle_{nullptr};
  std::uint32_t width_{0};
  std::uint32_t height_{0};
  Microsoft::WRL::ComPtr<ID3D11Device> device_;
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> device_context_;
  Microsoft::WRL::ComPtr<IDXGISwapChain1> swap_chain_;
};

}  // namespace defgame::runtime::presentation
