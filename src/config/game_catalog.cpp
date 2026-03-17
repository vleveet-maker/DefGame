#include "config/game_catalog.h"

#include <windows.h>

#include <algorithm>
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

std::wstring normalize_wide_ascii(std::wstring value) {
  value = trim_wide(std::move(value));
  std::transform(value.begin(), value.end(), value.begin(), [](wchar_t character) {
    return static_cast<wchar_t>(::towlower(character));
  });
  return value;
}

bool parse_bool(std::wstring_view value) {
  const auto normalized = normalize_wide_ascii(std::wstring(value));
  return normalized == L"1" || normalized == L"true" || normalized == L"yes" || normalized == L"on";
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
    const std::wstring section(cursor);
    sections.push_back(section);
    cursor += section.size() + 1;
  }
  return sections;
}

}  // namespace

std::vector<ConfiguredGame> LoadGameCatalog(std::wstring_view ini_path_view) {
  const std::wstring ini_path(ini_path_view);
  std::vector<ConfiguredGame> games;

  for (const auto& section : load_sections(ini_path)) {
    if (!section.starts_with(L"game.")) {
      continue;
    }

    ConfiguredGame game;
    game.id = read_ini_value(section, L"id", ini_path);
    game.display_name = read_ini_value(section, L"display_name", ini_path);
    const auto enabled_value = read_ini_value(section, L"enabled", ini_path);
    game.enabled = enabled_value.empty() ? true : parse_bool(enabled_value);
    game.exe_path = read_ini_value(section, L"exe_path", ini_path);
    game.working_dir = read_ini_value(section, L"working_dir", ini_path);
    game.launch_args = read_ini_value(section, L"launch_args", ini_path);
    game.capture_source = read_ini_value(section, L"capture_source", ini_path);
    game.preferred_backend = read_ini_value(section, L"preferred_backend", ini_path);
    game.default_profile = normalize_wide_ascii(read_ini_value(section, L"default_profile", ini_path));
    game.pace_class = normalize_wide_ascii(read_ini_value(section, L"pace_class", ini_path));
    game.cpu_profile = normalize_wide_ascii(read_ini_value(section, L"cpu_profile", ini_path));
    game.rtx_profile = normalize_wide_ascii(read_ini_value(section, L"rtx_profile", ini_path));
    game.allow_bypass_on_cpu = parse_bool(read_ini_value(section, L"allow_bypass_on_cpu", ini_path));

    if (game.default_profile.empty()) {
      game.default_profile = L"safe";
    }
    if (game.pace_class.empty()) {
      game.pace_class = L"slow";
    }
    if (game.cpu_profile.empty()) {
      game.cpu_profile = game.default_profile;
    }
    if (game.rtx_profile.empty()) {
      game.rtx_profile = game.default_profile;
    }

    if (!game.enabled) {
      continue;
    }
    games.push_back(std::move(game));
  }

  return games;
}

}  // namespace defgame::config
