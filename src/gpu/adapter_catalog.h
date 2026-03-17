#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace defgame::gpu {

struct GpuAdapterEntry {
  std::wstring display_name;
  std::uint32_t vendor_id{0};
  std::uint32_t device_id{0};
  std::uint64_t dedicated_video_memory_mb{0};
  std::uint32_t preference_rank{0};
  std::wstring quality_tier;
  std::wstring execution_lane;
  bool is_integrated{false};
  bool supports_rtx_path{false};
  LUID adapter_luid{};
};

std::vector<GpuAdapterEntry> LoadGpuAdapterEntries();
std::wstring FormatGpuAdapterLabel(const GpuAdapterEntry& entry);

}  // namespace defgame::gpu
