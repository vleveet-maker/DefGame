#include "runtime/diagnostic_remaster.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace defgame::runtime::inference {

namespace {

std::uint8_t clamp_u8(float value) {
  return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 255.0f));
}

std::size_t pixel_offset(std::uint32_t width, std::uint32_t x, std::uint32_t y) {
  return (static_cast<std::size_t>(y) * width + x) * 4;
}

float luminance_for(const CpuImage& image, std::uint32_t x, std::uint32_t y) {
  const std::size_t offset = pixel_offset(image.width, x, y);
  const float blue = static_cast<float>(image.pixels[offset + 0]);
  const float green = static_cast<float>(image.pixels[offset + 1]);
  const float red = static_cast<float>(image.pixels[offset + 2]);
  return blue * 0.114f + green * 0.587f + red * 0.299f;
}

}  // namespace

bool ApplyDiagnosticRemaster(const CpuImage& input_image, CpuImage& output_image, std::string& error) {
  if (input_image.width == 0 || input_image.height == 0 || input_image.pixels.empty()) {
    error = "diagnostic_input_image_empty";
    return false;
  }

  const std::size_t pixel_count =
    static_cast<std::size_t>(input_image.width) * static_cast<std::size_t>(input_image.height);
  std::vector<float> luminance(pixel_count, 0.0f);
  std::vector<float> local_average(pixel_count, 0.0f);

  for (std::uint32_t y = 0; y < input_image.height; ++y) {
    for (std::uint32_t x = 0; x < input_image.width; ++x) {
      luminance[static_cast<std::size_t>(y) * input_image.width + x] = luminance_for(input_image, x, y);
    }
  }

  constexpr std::array<float, 9> kKernel = {1.0f, 2.0f, 1.0f, 2.0f, 4.0f, 2.0f, 1.0f, 2.0f, 1.0f};
  for (std::uint32_t y = 0; y < input_image.height; ++y) {
    for (std::uint32_t x = 0; x < input_image.width; ++x) {
      float weighted_sum = 0.0f;
      float total_weight = 0.0f;
      std::size_t kernel_index = 0;
      for (int ky = -1; ky <= 1; ++ky) {
        const std::uint32_t sample_y = std::clamp<int>(static_cast<int>(y) + ky, 0, input_image.height - 1);
        for (int kx = -1; kx <= 1; ++kx) {
          const std::uint32_t sample_x = std::clamp<int>(static_cast<int>(x) + kx, 0, input_image.width - 1);
          const float weight = kKernel[kernel_index++];
          weighted_sum += luminance[static_cast<std::size_t>(sample_y) * input_image.width + sample_x] * weight;
          total_weight += weight;
        }
      }
      local_average[static_cast<std::size_t>(y) * input_image.width + x] = weighted_sum / total_weight;
    }
  }

  output_image.width = input_image.width;
  output_image.height = input_image.height;
  output_image.pixels.assign(input_image.pixels.size(), 0);

  for (std::uint32_t y = 0; y < input_image.height; ++y) {
    for (std::uint32_t x = 0; x < input_image.width; ++x) {
      const std::size_t index = static_cast<std::size_t>(y) * input_image.width + x;
      const std::size_t offset = pixel_offset(input_image.width, x, y);
      const float blue = static_cast<float>(input_image.pixels[offset + 0]);
      const float green = static_cast<float>(input_image.pixels[offset + 1]);
      const float red = static_cast<float>(input_image.pixels[offset + 2]);
      const float alpha = static_cast<float>(input_image.pixels[offset + 3]);
      const float gray = luminance[index];
      const float detail = gray - local_average[index];
      const float lifted_gray = gray * 1.02f + detail * 0.42f + 2.0f;
      const float saturation = 1.04f;

      float remastered_red = lifted_gray + (red - gray) * saturation;
      float remastered_green = lifted_gray + (green - gray) * (saturation * 0.99f);
      float remastered_blue = lifted_gray + (blue - gray) * (saturation * 0.98f);

      const float edge_boost = std::clamp(detail * 0.12f, -6.0f, 6.0f);
      remastered_red += edge_boost;
      remastered_green += edge_boost * 0.90f;
      remastered_blue += edge_boost * 0.82f;

      output_image.pixels[offset + 0] = clamp_u8(remastered_blue);
      output_image.pixels[offset + 1] = clamp_u8(remastered_green);
      output_image.pixels[offset + 2] = clamp_u8(remastered_red);
      output_image.pixels[offset + 3] = clamp_u8(alpha);
    }
  }

  return true;
}

}  // namespace defgame::runtime::inference
