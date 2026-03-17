#include "compatibility/compatibility_catalog.h"

#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <sstream>
#include <string>
#include <vector>

namespace defgame::compatibility {

namespace {

std::wstring trim_wide(std::wstring value) {
  auto is_space = [](wchar_t character) { return ::iswspace(character) != 0; };
  value.erase(value.begin(), std::find_if(value.begin(), value.end(), [&](wchar_t c) { return !is_space(c); }));
  value.erase(std::find_if(value.rbegin(), value.rend(), [&](wchar_t c) { return !is_space(c); }).base(), value.end());
  return value;
}

std::wstring normalize_wide_ascii(std::wstring value) {
  value = trim_wide(std::move(value));
  std::transform(value.begin(), value.end(), value.begin(), [](wchar_t character) {
    return static_cast<wchar_t>(::towlower(character));
  });
  return value;
}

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

int parse_int(std::wstring_view value) {
  const auto normalized = trim_wide(std::wstring(value));
  if (normalized.empty()) {
    return 0;
  }
  return std::stoi(normalized);
}

std::wstring default_if_empty(std::wstring value, std::wstring_view fallback) {
  value = normalize_wide_ascii(std::move(value));
  if (value.empty()) {
    return std::wstring(fallback);
  }
  return value;
}

}  // namespace

std::vector<CompatibilityProfile> LoadCompatibilityProfiles(std::wstring_view ini_path_view) {
  const std::wstring ini_path(ini_path_view);
  std::vector<CompatibilityProfile> profiles;

  for (const auto& section : load_sections(ini_path)) {
    if (!section.starts_with(L"compat.")) {
      continue;
    }

    CompatibilityProfile profile;
    profile.profile_id = section;
    profile.game_id = normalize_wide_ascii(read_ini_value(section, L"game_id", ini_path));
    profile.support_tier = default_if_empty(read_ini_value(section, L"support_tier", ini_path), L"functional-candidate");
    profile.validation_lane = default_if_empty(read_ini_value(section, L"validation_lane", ini_path), L"ultra9-functional");
    profile.preferred_pipeline_mode = normalize_wide_ascii(read_ini_value(section, L"preferred_pipeline_mode", ini_path));
    profile.preferred_provider = normalize_wide_ascii(read_ini_value(section, L"preferred_provider", ini_path));
    profile.preferred_profile_tier = normalize_wide_ascii(read_ini_value(section, L"preferred_profile_tier", ini_path));
    profile.preferred_backend = normalize_wide_ascii(read_ini_value(section, L"preferred_backend", ini_path));
    profile.capture_source_override = normalize_wide_ascii(read_ini_value(section, L"capture_source_override", ini_path));
    profile.wrapper_hint = default_if_empty(read_ini_value(section, L"wrapper_hint", ini_path), L"none");
    profile.notes_slug = normalize_wide_ascii(read_ini_value(section, L"notes_slug", ini_path));
    profile.minimum_probe_seconds = parse_int(read_ini_value(section, L"minimum_probe_seconds", ini_path));
    profiles.push_back(std::move(profile));
  }

  return profiles;
}

const CompatibilityProfile* FindCompatibilityProfileByGameId(
  const std::vector<CompatibilityProfile>& profiles,
  std::wstring_view game_id) {
  const auto normalized = normalize_wide_ascii(std::wstring(game_id));
  for (const auto& profile : profiles) {
    if (profile.game_id == normalized) {
      return &profile;
    }
  }
  return nullptr;
}

std::wstring FormatCompatibilityLabel(const CompatibilityProfile& profile) {
  std::wostringstream stream;
  stream << profile.support_tier << L" [" << profile.validation_lane;
  if (!profile.wrapper_hint.empty() && profile.wrapper_hint != L"none") {
    stream << L", " << profile.wrapper_hint;
  }
  stream << L"]";
  return stream.str();
}

}  // namespace defgame::compatibility
