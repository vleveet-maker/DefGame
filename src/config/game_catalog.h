#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace defgame::config {

struct ConfiguredGame {
  std::wstring id;
  std::wstring display_name;
  std::wstring exe_path;
  std::wstring working_dir;
  std::wstring launch_args;
  std::wstring capture_source;
  std::wstring preferred_backend;
  std::wstring default_profile;
};

std::vector<ConfiguredGame> LoadGameCatalog(std::wstring_view ini_path);

}  // namespace defgame::config
