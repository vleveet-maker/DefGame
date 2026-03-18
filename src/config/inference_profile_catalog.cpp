#include "config/inference_profile_catalog.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace defgame::config {

namespace {

std::wstring read_ini_value(const std::wstring& section, const std::wstring& key, const std::wstring& ini_path) {
  std::vector<wchar_t> buffer(1024, L'\0');
  const DWORD written = GetPrivateProfileStringW(
    section.c_str(),
    key.c_str(),
    L"",
    buffer.data(),
    static_cast<DWORD>(buffer.size()),
    ini_path.c_str());
  return std::wstring(buffer.data(), written);
}

std::vector<std::wstring> load_sections(const std::wstring& ini_path) {
  std::vector<wchar_t> buffer(4096, L'\0');
  DWORD written = 0;
  while (true) {
    written = GetPrivateProfileSectionNamesW(
      buffer.data(),
      static_cast<DWORD>(buffer.size()),
      ini_path.c_str());
    if (written + 2 < buffer.size()) {
      break;
    }
    buffer.resize(buffer.size() * 2, L'\0');
  }

  std::vector<std::wstring> sections;
  const wchar_t* cursor = buffer.data();
  while (*cursor != L'\0') {
    sections.emplace_back(cursor);
    cursor += sections.back().size() + 1;
  }
  return sections;
}

std::string to_utf8(std::wstring_view value) {
  if (value.empty()) {
    return {};
  }

  const int required = WideCharToMultiByte(
    CP_UTF8,
    0,
    value.data(),
    static_cast<int>(value.size()),
    nullptr,
    0,
    nullptr,
    nullptr);
  if (required <= 0) {
    return {};
  }

  std::string output(static_cast<std::size_t>(required), '\0');
  WideCharToMultiByte(
    CP_UTF8,
    0,
    value.data(),
    static_cast<int>(value.size()),
    output.data(),
    required,
    nullptr,
    nullptr);
  return output;
}

std::string trim_ascii(std::string value) {
  auto is_space = [](unsigned char character) { return std::isspace(character) != 0; };
  value.erase(value.begin(), std::find_if(value.begin(), value.end(), [&](char c) { return !is_space(static_cast<unsigned char>(c)); }));
  value.erase(std::find_if(value.rbegin(), value.rend(), [&](char c) { return !is_space(static_cast<unsigned char>(c)); }).base(), value.end());
  return value;
}

std::string normalize_ascii(std::string value) {
  value = trim_ascii(std::move(value));
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
}

bool parse_bool(std::wstring_view value) {
  const auto utf8 = normalize_ascii(to_utf8(value));
  return utf8 == "1" || utf8 == "true" || utf8 == "yes" || utf8 == "on";
}

std::uint32_t parse_u32(const std::wstring& value) {
  if (value.empty()) {
    return 0;
  }
  return static_cast<std::uint32_t>(std::stoul(value));
}

}  // namespace

std::vector<InferenceProfile> LoadInferenceProfiles(std::wstring_view ini_path_view) {
  const std::wstring ini_path(ini_path_view);
  std::vector<InferenceProfile> profiles;

  for (const auto& section : load_sections(ini_path)) {
    if (!section.starts_with(L"profile.")) {
      continue;
    }

    InferenceProfile profile;
    profile.tier = read_ini_value(section, L"tier", ini_path);
    profile.model_id = trim_ascii(to_utf8(read_ini_value(section, L"model_id", ini_path)));
    profile.model_path = read_ini_value(section, L"model_path", ini_path);
    profile.accelerator_backend_id = read_ini_value(section, L"accelerator_backend", ini_path);
    profile.internal_width = parse_u32(read_ini_value(section, L"internal_width", ini_path));
    profile.internal_height = parse_u32(read_ini_value(section, L"internal_height", ini_path));
    profile.preferred_provider = normalize_ascii(to_utf8(read_ini_value(section, L"preferred_provider", ini_path)));
    profile.fallback_provider = normalize_ascii(to_utf8(read_ini_value(section, L"fallback_provider", ini_path)));
    profile.allow_cpu_fallback = parse_bool(read_ini_value(section, L"allow_cpu_fallback", ini_path));
    profiles.push_back(std::move(profile));
  }

  return profiles;
}

std::optional<InferenceProfile> FindInferenceProfileForTier(
  const std::vector<InferenceProfile>& profiles,
  std::string_view tier) {
  const std::wstring tier_wide(tier.begin(), tier.end());
  for (const auto& profile : profiles) {
    if (profile.tier == tier_wide) {
      return profile;
    }
  }
  return std::nullopt;
}

}  // namespace defgame::config
