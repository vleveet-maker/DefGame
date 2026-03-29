#include "config/accelerator_backend_catalog.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cwctype>
#include <string>
#include <vector>

namespace defgame::config {

namespace {

std::wstring trim_wide(std::wstring value) {
  auto is_space = [](wchar_t character) { return ::iswspace(character) != 0; };
  value.erase(value.begin(), std::find_if(value.begin(), value.end(), [&](wchar_t c) { return !is_space(c); }));
  value.erase(std::find_if(value.rbegin(), value.rend(), [&](wchar_t c) { return !is_space(c); }).base(), value.end());
  return value;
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

std::string normalize_ascii(std::string value) {
  value.erase(
    value.begin(),
    std::find_if(value.begin(), value.end(), [](unsigned char c) { return std::isspace(c) == 0; }));
  value.erase(
    std::find_if(value.rbegin(), value.rend(), [](unsigned char c) { return std::isspace(c) == 0; }).base(),
    value.end());
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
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
  std::vector<wchar_t> buffer(2048, L'\0');
  const DWORD written = GetPrivateProfileStringW(
    section.c_str(),
    key.c_str(),
    L"",
    buffer.data(),
    static_cast<DWORD>(buffer.size()),
    ini_path.c_str());
  return std::wstring(buffer.data(), written);
}

std::uint32_t parse_u32(const std::wstring& value, std::uint32_t fallback) {
  if (value.empty()) {
    return fallback;
  }

  try {
    return static_cast<std::uint32_t>(std::stoul(value));
  } catch (...) {
    return fallback;
  }
}

double parse_double(const std::wstring& value, double fallback) {
  if (value.empty()) {
    return fallback;
  }

  try {
    return std::stod(value);
  } catch (...) {
    return fallback;
  }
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

}  // namespace

std::vector<AcceleratorBackendProfile> LoadAcceleratorBackendProfiles(std::wstring_view ini_path_view) {
  const std::wstring ini_path(ini_path_view);
  std::vector<AcceleratorBackendProfile> profiles;

  for (const auto& section : load_sections(ini_path)) {
    if (!section.starts_with(L"backend.")) {
      continue;
    }

    AcceleratorBackendProfile profile;
    profile.backend_id = normalize_wide_ascii(read_ini_value(section, L"backend_id", ini_path));
    if (profile.backend_id.empty()) {
      profile.backend_id = normalize_wide_ascii(section.substr(8));
    }
    profile.backend_kind = normalize_ascii(to_utf8(read_ini_value(section, L"backend_kind", ini_path)));
    profile.device_preference = trim_wide(read_ini_value(section, L"device_preference", ini_path));
    profile.text_encode_device = trim_wide(read_ini_value(section, L"text_encode_device", ini_path));
    profile.denoise_device = trim_wide(read_ini_value(section, L"denoise_device", ini_path));
    profile.vae_device = trim_wide(read_ini_value(section, L"vae_device", ini_path));
    profile.artifact_kind = normalize_ascii(to_utf8(read_ini_value(section, L"artifact_kind", ini_path)));
    profile.artifact_path = trim_wide(read_ini_value(section, L"artifact_path", ini_path));
    profile.style_prompt_mode = normalize_ascii(to_utf8(read_ini_value(section, L"style_prompt_mode", ini_path)));
    profile.cache_dir = trim_wide(read_ini_value(section, L"cache_dir", ini_path));
    profile.load_config_json = trim_wide(read_ini_value(section, L"load_config_json", ini_path));
    profile.performance_hint = trim_wide(read_ini_value(section, L"performance_hint", ini_path));
    profile.num_inference_steps = parse_u32(read_ini_value(section, L"num_inference_steps", ini_path), 1);
    profile.strength = parse_double(read_ini_value(section, L"strength", ini_path), 0.18);
    profile.guidance_scale = parse_double(read_ini_value(section, L"guidance_scale", ini_path), 1.0);
    profiles.push_back(std::move(profile));
  }

  return profiles;
}

const AcceleratorBackendProfile* FindAcceleratorBackendProfileById(
  const std::vector<AcceleratorBackendProfile>& profiles,
  std::wstring_view backend_id) {
  const auto normalized = normalize_wide_ascii(std::wstring(backend_id));
  for (const auto& profile : profiles) {
    if (profile.backend_id == normalized) {
      return &profile;
    }
  }
  return nullptr;
}

}  // namespace defgame::config
