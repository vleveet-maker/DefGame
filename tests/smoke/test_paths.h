#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <windows.h>

namespace defgame::tests {

inline std::filesystem::path ModuleDirectory() {
  std::vector<wchar_t> buffer(MAX_PATH);
  const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
}

inline std::filesystem::path FindProjectRoot(std::filesystem::path start) {
  auto current = std::move(start);
  while (!current.empty()) {
    if (std::filesystem::exists(current / "tests" / "fixtures") &&
        std::filesystem::exists(current / "config")) {
      return current;
    }

    const auto parent = current.parent_path();
    if (parent == current) {
      break;
    }
    current = parent;
  }

  return {};
}

inline std::filesystem::path RequireProjectRoot(std::filesystem::path start = ModuleDirectory()) {
  const auto root = FindProjectRoot(std::move(start));
  if (!root.empty()) {
    return root;
  }

  return std::filesystem::current_path();
}

inline std::filesystem::path FixtureRoot(std::filesystem::path start = ModuleDirectory()) {
  return RequireProjectRoot(std::move(start)) / "tests" / "fixtures";
}

}  // namespace defgame::tests
