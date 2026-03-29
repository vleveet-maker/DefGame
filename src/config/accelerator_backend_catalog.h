#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace defgame::config {

struct AcceleratorBackendProfile {
  std::wstring backend_id;
  std::string backend_kind;
  std::wstring device_preference;
  std::wstring text_encode_device;
  std::wstring denoise_device;
  std::wstring vae_device;
  std::string artifact_kind;
  std::wstring artifact_path;
  std::string style_prompt_mode;
  std::wstring cache_dir;
  std::wstring load_config_json;
  std::wstring performance_hint;
  std::uint32_t num_inference_steps{1};
  double strength{0.18};
  double guidance_scale{1.0};
};

std::vector<AcceleratorBackendProfile> LoadAcceleratorBackendProfiles(std::wstring_view ini_path);
const AcceleratorBackendProfile* FindAcceleratorBackendProfileById(
  const std::vector<AcceleratorBackendProfile>& profiles,
  std::wstring_view backend_id);

}  // namespace defgame::config
