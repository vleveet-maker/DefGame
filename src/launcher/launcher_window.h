#pragma once

#include <windows.h>

#include <filesystem>
#include <string>
#include <vector>

#include "adaptive/profile_resolver.h"
#include "compatibility/compatibility_catalog.h"
#include "config/accelerator_backend_catalog.h"
#include "config/game_catalog.h"
#include "config/inference_profile_catalog.h"
#include "gpu/adapter_catalog.h"
#include "session/session_orchestrator.h"
#include "session/session_request.h"

namespace defgame::launcher {

struct LauncherStateSnapshot {
  std::size_t game_count{0};
  std::size_t adapter_count{0};
  std::wstring selected_game_id;
  std::wstring selected_quality_tier;
  std::wstring selected_execution_lane;
  std::wstring selected_pace_class;
  std::wstring override_mode;
  std::wstring effective_pipeline_mode;
  std::wstring effective_provider;
  std::wstring effective_profile_tier;
  std::wstring effective_present_mode;
  std::wstring effective_backend_kind;
  std::wstring effective_accelerator_device;
  std::wstring effective_artifact_kind;
  std::wstring effective_style_prompt_mode;
  std::wstring effective_artifact_path;
  std::wstring effective_artifact_issue;
  std::wstring adaptive_reason;
  std::wstring selected_support_tier;
  std::wstring selected_validation_lane;
  std::wstring selected_wrapper_hint;
  std::wstring selected_notes_slug;
  bool effective_artifact_ready{false};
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
  void setRuntimeExePath(std::filesystem::path runtime_exe_path);
  void setSessionReportPath(std::filesystem::path session_report_path);
  void setAdaptiveRulesPath(std::filesystem::path adaptive_rules_path);
  void setCompatibilityProfilesPath(std::filesystem::path compatibility_profiles_path);
  void setInferenceProfilesPath(std::filesystem::path inference_profiles_path);
  void setAcceleratorProfilesPath(std::filesystem::path accelerator_profiles_path);
  bool selectGameById(std::wstring_view game_id);
  bool selectAdapterByIndex(int adapter_index);
  bool selectOverrideMode(std::wstring_view override_mode);
  void setStylePrompt(std::wstring_view style_prompt);
  bool startSession();

  [[nodiscard]] LauncherStateSnapshot snapshot() const;
  [[nodiscard]] const session::SessionLaunchResult& lastLaunchResult() const;

private:
  static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
  LRESULT handleMessage(UINT message, WPARAM wparam, LPARAM lparam);
  void createControls();
  void populateControls();
  void updateStartButton();
  void updateStatusLabel(const std::wstring& text);
  int selectedGameIndex() const;
  int selectedAdapterIndex() const;
  [[nodiscard]] const config::ConfiguredGame* selectedGame() const;
  [[nodiscard]] const gpu::GpuAdapterEntry* selectedAdapter() const;
  [[nodiscard]] std::wstring currentOverrideMode() const;
  [[nodiscard]] adaptive::AdaptiveDecision currentAdaptiveDecision() const;
  [[nodiscard]] const compatibility::CompatibilityProfile* currentCompatibilityProfile() const;
  [[nodiscard]] std::wstring currentStylePrompt() const;
  [[nodiscard]] std::filesystem::path activeSessionPath() const;
  [[nodiscard]] session::SessionLaunchRequest buildLaunchRequest() const;
  void loadAdaptiveRules();
  void loadCompatibilityProfiles();
  void loadInferenceProfiles();
  void loadAcceleratorProfiles();

  HINSTANCE instance_{nullptr};
  HWND window_handle_{nullptr};
  HWND game_combo_{nullptr};
  HWND device_combo_{nullptr};
  HWND override_combo_{nullptr};
  HWND style_prompt_edit_{nullptr};
  HWND status_label_{nullptr};
  HWND start_button_{nullptr};
  std::vector<config::ConfiguredGame> games_;
  std::vector<gpu::GpuAdapterEntry> adapters_;
  std::filesystem::path adaptive_rules_path_;
  std::vector<adaptive::AdaptiveRule> adaptive_rules_;
  std::filesystem::path compatibility_profiles_path_;
  std::vector<compatibility::CompatibilityProfile> compatibility_profiles_;
  std::filesystem::path inference_profiles_path_;
  std::vector<config::InferenceProfile> inference_profiles_;
  std::filesystem::path accelerator_profiles_path_;
  std::vector<config::AcceleratorBackendProfile> accelerator_profiles_;
  std::filesystem::path runtime_exe_path_;
  std::filesystem::path session_report_path_;
  session::SessionOrchestrator orchestrator_{};
};

}  // namespace defgame::launcher
