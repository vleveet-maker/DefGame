#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace defgame::config {

struct InferenceProfile {
  std::wstring tier;
  std::string model_id;
  std::wstring model_path;
  std::wstring accelerator_backend_id;
  std::uint32_t internal_width{0};
  std::uint32_t internal_height{0};
  std::string preferred_provider;
  std::string fallback_provider;
  bool allow_cpu_fallback{false};
};

std::vector<InferenceProfile> LoadInferenceProfiles(std::wstring_view ini_path);
std::optional<InferenceProfile> FindInferenceProfileForTier(
  const std::vector<InferenceProfile>& profiles,
  std::string_view tier);

}  // namespace defgame::config
