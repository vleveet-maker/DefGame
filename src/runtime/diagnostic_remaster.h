#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace defgame::runtime::inference {

struct CpuImage {
  std::uint32_t width{0};
  std::uint32_t height{0};
  std::vector<std::uint8_t> pixels;
};

bool ApplyDiagnosticRemaster(const CpuImage& input_image, CpuImage& output_image, std::string& error);

}  // namespace defgame::runtime::inference
