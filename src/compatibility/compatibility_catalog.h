#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace defgame::compatibility {

struct CompatibilityProfile {
  std::wstring profile_id;
  std::wstring game_id;
  std::wstring support_tier;
  std::wstring validation_lane;
  std::wstring preferred_pipeline_mode;
  std::wstring preferred_provider;
  std::wstring preferred_profile_tier;
  std::wstring preferred_backend;
  std::wstring capture_source_override;
  std::wstring wrapper_hint;
  std::wstring notes_slug;
  int minimum_probe_seconds{0};
};

std::vector<CompatibilityProfile> LoadCompatibilityProfiles(std::wstring_view ini_path);
const CompatibilityProfile* FindCompatibilityProfileByGameId(
  const std::vector<CompatibilityProfile>& profiles,
  std::wstring_view game_id);
std::wstring FormatCompatibilityLabel(const CompatibilityProfile& profile);

}  // namespace defgame::compatibility
