#pragma once

#include <windows.h>

#include <filesystem>
#include <string>
#include <vector>

#include "config/game_catalog.h"
#include "gpu/adapter_catalog.h"

namespace defgame::launcher {

struct LauncherStateSnapshot {
  std::size_t game_count{0};
  std::size_t adapter_count{0};
  std::wstring selected_game_id;
  std::wstring selected_quality_tier;
  bool prompt_allows_free_text{true};
  bool start_enabled{false};
};

class LauncherWindow {
public:
  LauncherWindow(
    std::vector<config::ConfiguredGame> games,
    std::vector<gpu::GpuAdapterEntry> adapters);
  ~LauncherWindow();

  bool initialize(HINSTANCE instance, bool show_window);
  int run();

  [[nodiscard]] LauncherStateSnapshot snapshot() const;

private:
  static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
  LRESULT handleMessage(UINT message, WPARAM wparam, LPARAM lparam);
  void createControls();
  void populateControls();
  void updateStartButton();
  void updateStatusLabel(const std::wstring& text);
  int selectedGameIndex() const;
  int selectedAdapterIndex() const;

  HINSTANCE instance_{nullptr};
  HWND window_handle_{nullptr};
  HWND game_combo_{nullptr};
  HWND device_combo_{nullptr};
  HWND style_prompt_edit_{nullptr};
  HWND status_label_{nullptr};
  HWND start_button_{nullptr};
  std::vector<config::ConfiguredGame> games_;
  std::vector<gpu::GpuAdapterEntry> adapters_;
};

}  // namespace defgame::launcher
