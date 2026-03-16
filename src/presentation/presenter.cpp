#include "presentation/presenter.h"

#include <algorithm>

namespace defgame::runtime::presentation {

namespace {

using Microsoft::WRL::ComPtr;

}  // namespace

Presenter::Presenter() = default;

Presenter::~Presenter() {
  shutdown();
}

bool Presenter::initialize(ID3D11Device* device, HWND window_handle, std::uint32_t width, std::uint32_t height) {
  if (device == nullptr || window_handle == nullptr) {
    return false;
  }

  device_ = device;
  device_->GetImmediateContext(&device_context_);
  window_handle_ = window_handle;
  return ensure_swap_chain(width, height);
}

bool Presenter::presentFrame(ID3D11Texture2D* source_texture, std::uint32_t width, std::uint32_t height) {
  if (source_texture == nullptr) {
    return false;
  }

  if (!ensure_swap_chain(width, height)) {
    return false;
  }

  ComPtr<ID3D11Texture2D> back_buffer;
  if (FAILED(swap_chain_->GetBuffer(0, IID_PPV_ARGS(&back_buffer)))) {
    return false;
  }

  device_context_->CopyResource(back_buffer.Get(), source_texture);
  return SUCCEEDED(swap_chain_->Present(0, 0));
}

IDXGISwapChain* Presenter::swap_chain() const {
  return swap_chain_.Get();
}

void Presenter::shutdown() {
  swap_chain_.Reset();
  device_context_.Reset();
  device_.Reset();
  window_handle_ = nullptr;
  width_ = 0;
  height_ = 0;
}

bool Presenter::ensure_swap_chain(std::uint32_t width, std::uint32_t height) {
  if (swap_chain_ && width_ == width && height_ == height) {
    return true;
  }

  if (width == 0 || height == 0) {
    return false;
  }

  width_ = width;
  height_ = height;

  if (swap_chain_) {
    if (FAILED(swap_chain_->ResizeBuffers(2, width_, height_, DXGI_FORMAT_B8G8R8A8_UNORM, 0))) {
      swap_chain_.Reset();
    }
  }

  if (swap_chain_) {
    return true;
  }

  ComPtr<IDXGIDevice> dxgi_device;
  if (FAILED(device_.As(&dxgi_device))) {
    return false;
  }

  ComPtr<IDXGIAdapter> adapter;
  if (FAILED(dxgi_device->GetAdapter(&adapter))) {
    return false;
  }

  ComPtr<IDXGIFactory2> factory;
  if (FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) {
    return false;
  }

  DXGI_SWAP_CHAIN_DESC1 desc{};
  desc.Width = width_;
  desc.Height = height_;
  desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  desc.SampleDesc.Count = 1;
  desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  desc.BufferCount = 2;
  desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  desc.Scaling = DXGI_SCALING_STRETCH;
  desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

  return SUCCEEDED(factory->CreateSwapChainForHwnd(
    device_.Get(),
    window_handle_,
    &desc,
    nullptr,
    nullptr,
    &swap_chain_));
}

}  // namespace defgame::runtime::presentation
