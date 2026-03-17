#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace defgame::config {

struct ConfiguredGame {
  std::wstring id;
  std::wstring display_name;
  bool enabled{true};
  std::wstring exe_path;
  std::wstring working_dir;
  std::wstring launch_args;
  std::wstring capture_source;
  std::wstring preferred_backend;
  std::wstring default_profile;
  std::wstring pace_class;
  std::wstring cpu_profile;
  std::wstring rtx_profile;
  bool allow_bypass_on_cpu{false};
};

std::vector<ConfiguredGame> LoadGameCatalog(std::wstring_view ini_path);

}  // namespace defgame::config
