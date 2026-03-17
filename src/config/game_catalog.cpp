#include "config/game_catalog.h"

#include <windows.h>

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
    game.exe_path = read_ini_value(section, L"exe_path", ini_path);
    game.working_dir = read_ini_value(section, L"working_dir", ini_path);
    game.launch_args = read_ini_value(section, L"launch_args", ini_path);
    game.capture_source = read_ini_value(section, L"capture_source", ini_path);
    game.preferred_backend = read_ini_value(section, L"preferred_backend", ini_path);
    game.default_profile = read_ini_value(section, L"default_profile", ini_path);
    games.push_back(std::move(game));
  }

  return games;
}

}  // namespace defgame::config
