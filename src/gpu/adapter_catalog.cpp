#include "gpu/adapter_catalog.h"

#include <dxgi1_6.h>
#include <wrl/client.h>

#include <cstdint>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace defgame::gpu {

namespace {

using Microsoft::WRL::ComPtr;

std::wstring determine_quality_tier(std::uint64_t dedicated_video_memory_mb) {
  if (dedicated_video_memory_mb >= 12288) {
    return L"ultra";
  }
  if (dedicated_video_memory_mb >= 8192) {
    return L"high";
  }
  if (dedicated_video_memory_mb >= 6144) {
    return L"balanced";
  }
  return L"safe";
}

std::uint64_t luid_key(const LUID& luid) {
  return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(luid.HighPart)) << 32U) |
         static_cast<std::uint32_t>(luid.LowPart);
}

void append_adapter_entry(
  IDXGIAdapter1* adapter,
  std::uint32_t preference_rank,
  std::unordered_set<std::uint64_t>& seen,
  std::vector<GpuAdapterEntry>& entries) {
  DXGI_ADAPTER_DESC1 desc{};
  if (FAILED(adapter->GetDesc1(&desc))) {
    return;
  }

  const auto key = luid_key(desc.AdapterLuid);
  if (seen.contains(key)) {
    return;
  }

  seen.insert(key);

  GpuAdapterEntry entry;
  entry.display_name = desc.Description;
  entry.vendor_id = desc.VendorId;
  entry.device_id = desc.DeviceId;
  entry.dedicated_video_memory_mb = desc.DedicatedVideoMemory / (1024ULL * 1024ULL);
  entry.preference_rank = preference_rank;
  entry.quality_tier = determine_quality_tier(entry.dedicated_video_memory_mb);
  entry.adapter_luid = desc.AdapterLuid;
  entries.push_back(std::move(entry));
}

}  // namespace

std::vector<GpuAdapterEntry> LoadGpuAdapterEntries() {
  std::vector<GpuAdapterEntry> entries;
  std::unordered_set<std::uint64_t> seen;

  ComPtr<IDXGIFactory1> factory1;
  if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory1)))) {
    return entries;
  }

  ComPtr<IDXGIFactory6> factory6;
  if (SUCCEEDED(factory1.As(&factory6))) {
    for (UINT index = 0;; ++index) {
      ComPtr<IDXGIAdapter1> adapter;
      const HRESULT hr = factory6->EnumAdapterByGpuPreference(
        index,
        DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
        IID_PPV_ARGS(&adapter));
      if (hr == DXGI_ERROR_NOT_FOUND) {
        break;
      }
      if (FAILED(hr)) {
        continue;
      }
      append_adapter_entry(adapter.Get(), index, seen, entries);
    }
  }

  if (entries.empty()) {
    for (UINT index = 0;; ++index) {
      ComPtr<IDXGIAdapter1> adapter;
      const HRESULT hr = factory1->EnumAdapters1(index, &adapter);
      if (hr == DXGI_ERROR_NOT_FOUND) {
        break;
      }
      if (FAILED(hr)) {
        continue;
      }
      append_adapter_entry(adapter.Get(), index, seen, entries);
    }
  }

  return entries;
}

std::wstring FormatGpuAdapterLabel(const GpuAdapterEntry& entry) {
  std::wostringstream stream;
  stream << entry.display_name
         << L" ["
         << entry.quality_tier
         << L", "
         << entry.dedicated_video_memory_mb
         << L" MB]";
  return stream.str();
}

}  // namespace defgame::gpu
