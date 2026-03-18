#include "presentation/presenter.h"

#include <algorithm>

namespace defgame::runtime::presentation {

namespace {

using Microsoft::WRL::ComPtr;

constexpr std::string_view kPresentModeProcessed = "processed";
constexpr std::string_view kPresentModeCompareVertical = "compare-vertical";

struct OutputDimensions {
  std::uint32_t width{0};
  std::uint32_t height{0};
};

OutputDimensions output_dimensions_for(std::uint32_t width, std::uint32_t height, std::string_view present_mode) {
  if (present_mode == kPresentModeCompareVertical) {
    return {
      width,
      height == 0 ? 0U : height * 2,
    };
  }
  return {width, height};
}

void copy_full_texture_region(
  ID3D11DeviceContext* device_context,
  ID3D11Texture2D* destination,
  ID3D11Texture2D* source,
  std::uint32_t destination_x,
  std::uint32_t destination_y,
  std::uint32_t width,
  std::uint32_t height) {
  if (device_context == nullptr || destination == nullptr || source == nullptr || width == 0 || height == 0) {
    return;
  }

  const D3D11_BOX source_box{
    0,
    0,
    0,
    width,
    height,
    1,
  };
  device_context->CopySubresourceRegion(
    destination,
    0,
    destination_x,
    destination_y,
    0,
    source,
    0,
    &source_box);
}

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
  return presentFrames(source_texture, source_texture, width, height, kPresentModeProcessed);
}

bool Presenter::presentFrames(
  ID3D11Texture2D* original_texture,
  ID3D11Texture2D* processed_texture,
  std::uint32_t width,
  std::uint32_t height,
  std::string_view present_mode) {
  ID3D11Texture2D* top_texture = original_texture != nullptr ? original_texture : processed_texture;
  ID3D11Texture2D* bottom_texture = processed_texture != nullptr ? processed_texture : original_texture;
  if (top_texture == nullptr || bottom_texture == nullptr) {
    return false;
  }

  const auto output_dimensions = output_dimensions_for(width, height, present_mode);
  if (output_dimensions.width == 0 || output_dimensions.height == 0) {
    return false;
  }

  const bool compare_vertical = present_mode == kPresentModeCompareVertical;
  if (!ensure_swap_chain(output_dimensions.width, output_dimensions.height)) {
    return false;
  }

  ComPtr<ID3D11Texture2D> back_buffer;
  if (FAILED(swap_chain_->GetBuffer(0, IID_PPV_ARGS(&back_buffer)))) {
    return false;
  }

  if (!compare_vertical) {
    device_context_->CopyResource(back_buffer.Get(), bottom_texture);
    return SUCCEEDED(swap_chain_->Present(0, 0));
  }

  copy_full_texture_region(device_context_.Get(), back_buffer.Get(), top_texture, 0, 0, width, height);
  copy_full_texture_region(device_context_.Get(), back_buffer.Get(), bottom_texture, 0, height, width, height);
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
