#include "runtime/diagnostic_remaster.h"

#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <string>

namespace {

using defgame::runtime::inference::ApplyDiagnosticRemaster;
using defgame::runtime::inference::CpuImage;

std::size_t pixel_offset(std::uint32_t width, std::uint32_t x, std::uint32_t y) {
  return (static_cast<std::size_t>(y) * width + x) * 4;
}

CpuImage make_fixture_image() {
  CpuImage image;
  image.width = 4;
  image.height = 4;
  image.pixels.assign(static_cast<std::size_t>(image.width) * image.height * 4, 0);

  for (std::uint32_t y = 0; y < image.height; ++y) {
    for (std::uint32_t x = 0; x < image.width; ++x) {
      const std::size_t offset = pixel_offset(image.width, x, y);
      const std::uint8_t base = static_cast<std::uint8_t>(36 + x * 28 + y * 19);
      image.pixels[offset + 0] = static_cast<std::uint8_t>(base + (x % 2 == 0 ? 6 : 18));
      image.pixels[offset + 1] = static_cast<std::uint8_t>(base + (y % 2 == 0 ? 12 : 24));
      image.pixels[offset + 2] = static_cast<std::uint8_t>(base + x * 9 + y * 4);
      image.pixels[offset + 3] = static_cast<std::uint8_t>(90 + x * 23 + y * 11);
    }
  }

  return image;
}

}  // namespace

int main() {
  const CpuImage input = make_fixture_image();
  CpuImage output;
  std::string error;
  if (!ApplyDiagnosticRemaster(input, output, error)) {
    std::cerr << "ApplyDiagnosticRemaster failed: " << error << '\n';
    return EXIT_FAILURE;
  }

  if (output.width != input.width || output.height != input.height || output.pixels.size() != input.pixels.size()) {
    std::cerr << "Diagnostic remaster changed image dimensions.\n";
    return EXIT_FAILURE;
  }

  std::uint64_t total_rgb_delta = 0;
  std::uint32_t changed_pixels = 0;
  for (std::size_t offset = 0; offset < input.pixels.size(); offset += 4) {
    if (output.pixels[offset + 3] != input.pixels[offset + 3]) {
      std::cerr << "Diagnostic remaster changed alpha channel.\n";
      return EXIT_FAILURE;
    }

    const std::uint64_t blue_delta =
      static_cast<std::uint64_t>(std::abs(static_cast<int>(output.pixels[offset + 0]) - static_cast<int>(input.pixels[offset + 0])));
    const std::uint64_t green_delta =
      static_cast<std::uint64_t>(std::abs(static_cast<int>(output.pixels[offset + 1]) - static_cast<int>(input.pixels[offset + 1])));
    const std::uint64_t red_delta =
      static_cast<std::uint64_t>(std::abs(static_cast<int>(output.pixels[offset + 2]) - static_cast<int>(input.pixels[offset + 2])));
    const std::uint64_t pixel_delta = blue_delta + green_delta + red_delta;
    total_rgb_delta += pixel_delta;
    if (pixel_delta >= 18) {
      ++changed_pixels;
    }
  }

  if (changed_pixels < 4) {
    std::cerr << "Diagnostic remaster did not change enough pixels. changed_pixels=" << changed_pixels << '\n';
    return EXIT_FAILURE;
  }

  if (total_rgb_delta < 180) {
    std::cerr << "Diagnostic remaster delta is too weak. total_rgb_delta=" << total_rgb_delta << '\n';
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
