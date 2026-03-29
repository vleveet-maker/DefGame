#include "launcher/launcher_window.h"

#include <commctrl.h>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <windows.h>

namespace defgame::launcher {

namespace {

constexpr wchar_t kWindowClassName[] = L"DefGameLauncherWindowClass";
constexpr wchar_t kWindowTitle[] = L"DefGame Launcher";

enum ControlId : int {
  kGameComboId = 1001,
  kDeviceComboId = 1002,
  kOverrideComboId = 1003,
  kStylePromptEditId = 1004,
  kStartButtonId = 1005,
  kStatusLabelId = 1006,
};

constexpr const wchar_t* kOverrideModes[] = {
  L"auto",
  L"prefer-speed",
  L"prefer-quality",
};

std::wstring expand_environment_strings(std::wstring value) {
  if (value.empty()) {
    return value;
  }

  std::vector<wchar_t> buffer(512, L'\0');
  DWORD written = ExpandEnvironmentStringsW(value.c_str(), buffer.data(), static_cast<DWORD>(buffer.size()));
  while (written > buffer.size()) {
    buffer.assign(written, L'\0');
    written = ExpandEnvironmentStringsW(value.c_str(), buffer.data(), static_cast<DWORD>(buffer.size()));
  }

  if (written == 0) {
    return value;
  }

  return std::wstring(buffer.data(), written - 1);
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

std::wstring choose_value(std::wstring value, std::wstring_view fallback) {
  if (value.empty()) {
    return std::wstring(fallback);
  }
  return value;
}

std::wstring format_accelerator_route_label(const config::AcceleratorBackendProfile& profile) {
  std::wstring text_device = choose_value(profile.text_encode_device, profile.device_preference);
  std::wstring denoise_device = choose_value(profile.denoise_device, profile.device_preference);
  std::wstring vae_device = choose_value(profile.vae_device, profile.device_preference);
  if (!text_device.empty() && text_device == denoise_device && denoise_device == vae_device) {
    return text_device;
  }
  return text_device + L"/" + denoise_device + L"/" + vae_device;
}

std::filesystem::path default_inference_config_path_for(const std::filesystem::path& runtime_exe_path) {
  if (!runtime_exe_path.empty()) {
    const auto candidate = runtime_exe_path.parent_path().parent_path() / "config" / "inference_profiles.ini";
    if (std::filesystem::exists(candidate)) {
      return candidate;
    }
  }
  return std::filesystem::current_path() / "config" / "inference_profiles.ini";
}

std::filesystem::path default_accelerator_config_path_for(const std::filesystem::path& runtime_exe_path) {
  if (!runtime_exe_path.empty()) {
    const auto candidate = runtime_exe_path.parent_path().parent_path() / "config" / "accelerator_backends.ini";
    if (std::filesystem::exists(candidate)) {
      return candidate;
    }
  }
  return std::filesystem::current_path() / "config" / "accelerator_backends.ini";
}

int override_index_for_mode(std::wstring_view override_mode) {
  const auto normalized = adaptive::NormalizeAdaptiveOverride(override_mode);
  for (int index = 0; index < static_cast<int>(std::size(kOverrideModes)); ++index) {
    if (normalized == kOverrideModes[index]) {
      return index;
    }
  }
  return 0;
}

}  // namespace

LauncherWindow::LauncherWindow(
  std::vector<config::ConfiguredGame> games,
  std::vector<gpu::GpuAdapterEntry> adapters)
  : games_(std::move(games)), adapters_(std::move(adapters)) {}

LauncherWindow::~LauncherWindow() = default;

bool LauncherWindow::initialize(HINSTANCE instance, bool show_window) {
  instance_ = instance;

  INITCOMMONCONTROLSEX common_controls{};
  common_controls.dwSize = sizeof(common_controls);
  common_controls.dwICC = ICC_STANDARD_CLASSES;
  InitCommonControlsEx(&common_controls);

  WNDCLASSW window_class{};
  window_class.lpfnWndProc = StaticWndProc;
  window_class.hInstance = instance_;
  window_class.lpszClassName = kWindowClassName;
  window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
  window_class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);

  RegisterClassW(&window_class);

  window_handle_ = CreateWindowExW(
    0,
    kWindowClassName,
    kWindowTitle,
    WS_OVERLAPPEDWINDOW,
    CW_USEDEFAULT,
    CW_USEDEFAULT,
    640,
    420,
    nullptr,
    nullptr,
    instance_,
    this);

  if (window_handle_ == nullptr) {
    return false;
  }

  createControls();
  populateControls();
  updateStartButton();

  ShowWindow(window_handle_, show_window ? SW_SHOW : SW_HIDE);
  UpdateWindow(window_handle_);
  return true;
}

int LauncherWindow::run() {
  MSG message{};
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
  return static_cast<int>(message.wParam);
}

void LauncherWindow::setRuntimeExePath(std::filesystem::path runtime_exe_path) {
  runtime_exe_path_ = std::move(runtime_exe_path);
  if (window_handle_ != nullptr) {
    loadInferenceProfiles();
    loadAcceleratorProfiles();
    updateStartButton();
  }
}

void LauncherWindow::setSessionReportPath(std::filesystem::path session_report_path) {
  session_report_path_ = std::move(session_report_path);
}

void LauncherWindow::setAdaptiveRulesPath(std::filesystem::path adaptive_rules_path) {
  adaptive_rules_path_ = std::move(adaptive_rules_path);
  if (window_handle_ != nullptr) {
    loadAdaptiveRules();
    updateStartButton();
  }
}

void LauncherWindow::setCompatibilityProfilesPath(std::filesystem::path compatibility_profiles_path) {
  compatibility_profiles_path_ = std::move(compatibility_profiles_path);
  if (window_handle_ != nullptr) {
    loadCompatibilityProfiles();
    updateStartButton();
  }
}

void LauncherWindow::setInferenceProfilesPath(std::filesystem::path inference_profiles_path) {
  inference_profiles_path_ = std::move(inference_profiles_path);
  if (window_handle_ != nullptr) {
    loadInferenceProfiles();
    updateStartButton();
  }
}

void LauncherWindow::setAcceleratorProfilesPath(std::filesystem::path accelerator_profiles_path) {
  accelerator_profiles_path_ = std::move(accelerator_profiles_path);
  if (window_handle_ != nullptr) {
    loadAcceleratorProfiles();
    updateStartButton();
  }
}

bool LauncherWindow::selectGameById(std::wstring_view game_id) {
  for (std::size_t index = 0; index < games_.size(); ++index) {
    if (games_[index].id == game_id) {
      SendMessageW(game_combo_, CB_SETCURSEL, static_cast<WPARAM>(index), 0);
      updateStartButton();
      return true;
    }
  }
  return false;
}

bool LauncherWindow::selectAdapterByIndex(int adapter_index) {
  if (adapter_index < 0 || adapter_index >= static_cast<int>(adapters_.size())) {
    return false;
  }
  SendMessageW(device_combo_, CB_SETCURSEL, static_cast<WPARAM>(adapter_index), 0);
  updateStartButton();
  return true;
}

bool LauncherWindow::selectOverrideMode(std::wstring_view override_mode) {
  if (override_combo_ == nullptr) {
    return false;
  }

  SendMessageW(
    override_combo_,
    CB_SETCURSEL,
    static_cast<WPARAM>(override_index_for_mode(override_mode)),
    0);
  updateStartButton();
  return true;
}

void LauncherWindow::setStylePrompt(std::wstring_view style_prompt) {
  const std::wstring prompt(style_prompt);
  SetWindowTextW(style_prompt_edit_, prompt.c_str());
}

bool LauncherWindow::startSession() {
  const auto* game = selectedGame();
  if (game == nullptr) {
    updateStatusLabel(L"Select a game before launching.");
    return false;
  }

  if (game->exe_path.empty()) {
    updateStatusLabel(L"Selected game is missing exe_path.");
    return false;
  }

  const auto* adapter = selectedAdapter();
  if (adapter == nullptr) {
    updateStatusLabel(L"Select a device profile before launching.");
    return false;
  }

  if (runtime_exe_path_.empty()) {
    updateStatusLabel(L"Runtime executable path is not configured.");
    return false;
  }

  const auto request = buildLaunchRequest();
  const auto session_path = activeSessionPath();
  if (!session::WriteActiveSessionJson(request, session_path.wstring())) {
    updateStatusLabel(L"Failed to write active-session.json.");
    return false;
  }

  if (!orchestrator_.Launch(request, runtime_exe_path_.wstring(), session_report_path_.wstring())) {
    updateStatusLabel(L"Session launch failed.");
    return false;
  }

  updateStatusLabel(L"Session started.");
  return true;
}

LauncherStateSnapshot LauncherWindow::snapshot() const {
  LauncherStateSnapshot state;
  state.game_count = games_.size();
  state.adapter_count = adapters_.size();
  state.prompt_allows_free_text = true;
  state.start_enabled = start_button_ != nullptr && IsWindowEnabled(start_button_) == TRUE;
  state.override_mode = currentOverrideMode();

  const int game_index = selectedGameIndex();
  if (game_index >= 0 && game_index < static_cast<int>(games_.size())) {
    const auto& game = games_[static_cast<std::size_t>(game_index)];
    state.selected_game_id = game.id;
    state.selected_pace_class = game.pace_class;
  }

  const int adapter_index = selectedAdapterIndex();
  if (adapter_index >= 0 && adapter_index < static_cast<int>(adapters_.size())) {
    const auto& adapter = adapters_[static_cast<std::size_t>(adapter_index)];
    state.selected_quality_tier = adapter.quality_tier;
    state.selected_execution_lane = adapter.execution_lane;
  }

  const auto decision = currentAdaptiveDecision();
  if (!decision.pipeline_mode.empty()) {
    state.effective_pipeline_mode = decision.pipeline_mode;
    state.effective_provider = decision.provider;
    state.effective_profile_tier = decision.profile_tier;
    state.adaptive_reason = decision.adaptive_reason;
  }
  state.effective_present_mode = L"compare-vertical";

  const auto* profile = currentCompatibilityProfile();
  if (profile != nullptr) {
    state.selected_support_tier = profile->support_tier;
    state.selected_validation_lane = profile->validation_lane;
    state.selected_wrapper_hint = profile->wrapper_hint;
    state.selected_notes_slug = profile->notes_slug;
    state.effective_pipeline_mode = choose_value(profile->preferred_pipeline_mode, state.effective_pipeline_mode);
    state.effective_provider = choose_value(profile->preferred_provider, state.effective_provider);
    state.effective_profile_tier = choose_value(profile->preferred_profile_tier, state.effective_profile_tier);
    if (state.effective_pipeline_mode == L"bypass") {
      state.effective_provider = L"bypass";
      state.effective_profile_tier = L"safe";
    }
  }

  if (!state.effective_profile_tier.empty()) {
    const auto tier_utf8 = to_utf8(state.effective_profile_tier);
    if (const auto inference_profile = config::FindInferenceProfileForTier(inference_profiles_, tier_utf8)) {
      if (!inference_profile->accelerator_backend_id.empty()) {
        if (const auto* accelerator_profile = config::FindAcceleratorBackendProfileById(
              accelerator_profiles_,
              inference_profile->accelerator_backend_id);
            accelerator_profile != nullptr) {
          state.effective_backend_kind =
            std::wstring(accelerator_profile->backend_kind.begin(), accelerator_profile->backend_kind.end());
          state.effective_accelerator_device = format_accelerator_route_label(*accelerator_profile);
          state.effective_artifact_kind =
            std::wstring(accelerator_profile->artifact_kind.begin(), accelerator_profile->artifact_kind.end());
          state.effective_style_prompt_mode =
            std::wstring(accelerator_profile->style_prompt_mode.begin(), accelerator_profile->style_prompt_mode.end());
          state.effective_artifact_path = expand_environment_strings(accelerator_profile->artifact_path);

          const auto artifact_path = std::filesystem::path(state.effective_artifact_path);
          if (state.effective_artifact_kind == L"procedural_filter") {
            state.effective_artifact_ready = true;
          } else if (!artifact_path.empty()) {
            std::error_code ec;
            const bool exists = std::filesystem::exists(artifact_path, ec);
            if (!exists || ec) {
              state.effective_artifact_issue =
                state.effective_artifact_kind == L"pipeline_dir" ? L"pipeline_dir_missing" : L"artifact_missing";
            } else if (state.effective_artifact_kind == L"pipeline_dir" &&
                       !std::filesystem::is_directory(artifact_path, ec)) {
              state.effective_artifact_issue = L"pipeline_dir_not_directory";
            } else if (state.effective_artifact_kind == L"onnx" &&
                       !std::filesystem::is_regular_file(artifact_path, ec)) {
              state.effective_artifact_issue = L"artifact_not_file";
            } else {
              state.effective_artifact_ready = true;
            }
          }
        }
      }
    }
  }

  return state;
}

const session::SessionLaunchResult& LauncherWindow::lastLaunchResult() const {
  return orchestrator_.last_result();
}

LRESULT CALLBACK LauncherWindow::StaticWndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
  LauncherWindow* self = nullptr;
  if (message == WM_NCCREATE) {
    auto* create_struct = reinterpret_cast<CREATESTRUCTW*>(lparam);
    self = static_cast<LauncherWindow*>(create_struct->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    self->window_handle_ = hwnd;
  } else {
    self = reinterpret_cast<LauncherWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }

  if (self != nullptr) {
    return self->handleMessage(message, wparam, lparam);
  }

  return DefWindowProcW(hwnd, message, wparam, lparam);
}

LRESULT LauncherWindow::handleMessage(UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
    case WM_COMMAND: {
      const int control_id = LOWORD(wparam);
      const int notify_code = HIWORD(wparam);
      if ((control_id == kGameComboId || control_id == kDeviceComboId || control_id == kOverrideComboId) &&
          notify_code == CBN_SELCHANGE) {
        updateStartButton();
        return 0;
      }
      if (control_id == kStartButtonId && notify_code == BN_CLICKED) {
        startSession();
        return 0;
      }
      break;
    }
    case WM_CLOSE:
      DestroyWindow(window_handle_);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }

  return DefWindowProcW(window_handle_, message, wparam, lparam);
}

void LauncherWindow::createControls() {
  CreateWindowExW(
    0,
    L"STATIC",
    L"Game",
    WS_CHILD | WS_VISIBLE,
    24,
    24,
    120,
    20,
    window_handle_,
    nullptr,
    instance_,
    nullptr);

  game_combo_ = CreateWindowExW(
    0,
    L"COMBOBOX",
    nullptr,
    WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
    24,
    48,
    280,
    200,
    window_handle_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kGameComboId)),
    instance_,
    nullptr);

  CreateWindowExW(
    0,
    L"STATIC",
    L"Device Profile",
    WS_CHILD | WS_VISIBLE,
    328,
    24,
    160,
    20,
    window_handle_,
    nullptr,
    instance_,
    nullptr);

  device_combo_ = CreateWindowExW(
    0,
    L"COMBOBOX",
    nullptr,
    WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
    328,
    48,
    264,
    200,
    window_handle_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDeviceComboId)),
    instance_,
    nullptr);

  CreateWindowExW(
    0,
    L"STATIC",
    L"Adaptive Bias",
    WS_CHILD | WS_VISIBLE,
    24,
    104,
    140,
    20,
    window_handle_,
    nullptr,
    instance_,
    nullptr);

  override_combo_ = CreateWindowExW(
    0,
    L"COMBOBOX",
    nullptr,
    WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
    24,
    128,
    280,
    200,
    window_handle_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kOverrideComboId)),
    instance_,
    nullptr);

  CreateWindowExW(
    0,
    L"STATIC",
    L"Style Prompt",
    WS_CHILD | WS_VISIBLE,
    24,
    168,
    140,
    20,
    window_handle_,
    nullptr,
    instance_,
    nullptr);

  style_prompt_edit_ = CreateWindowExW(
    WS_EX_CLIENTEDGE,
    L"EDIT",
    L"cinematic remaster",
    WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
    24,
    192,
    568,
    28,
    window_handle_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kStylePromptEditId)),
    instance_,
    nullptr);

  status_label_ = CreateWindowExW(
    0,
    L"STATIC",
    L"",
    WS_CHILD | WS_VISIBLE,
    24,
    240,
    560,
    40,
    window_handle_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kStatusLabelId)),
    instance_,
    nullptr);

  start_button_ = CreateWindowExW(
    0,
    L"BUTTON",
    L"Start",
    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
    472,
    304,
    120,
    36,
    window_handle_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kStartButtonId)),
    instance_,
    nullptr);
}

void LauncherWindow::populateControls() {
  loadAdaptiveRules();
  loadCompatibilityProfiles();
  loadInferenceProfiles();
  loadAcceleratorProfiles();

  for (std::size_t index = 0; index < games_.size(); ++index) {
    const auto item_index = static_cast<int>(SendMessageW(
      game_combo_,
      CB_ADDSTRING,
      0,
      reinterpret_cast<LPARAM>(games_[index].display_name.c_str())));
    SendMessageW(game_combo_, CB_SETITEMDATA, static_cast<WPARAM>(item_index), static_cast<LPARAM>(index));
  }

  if (!games_.empty()) {
    SendMessageW(game_combo_, CB_SETCURSEL, 0, 0);
  }

  for (const auto* label : {L"Auto", L"Prefer Speed", L"Prefer Quality"}) {
    SendMessageW(override_combo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
  }
  SendMessageW(override_combo_, CB_SETCURSEL, 0, 0);

  for (std::size_t index = 0; index < adapters_.size(); ++index) {
    const auto label = gpu::FormatGpuAdapterLabel(adapters_[index]);
    const auto item_index = static_cast<int>(SendMessageW(
      device_combo_,
      CB_ADDSTRING,
      0,
      reinterpret_cast<LPARAM>(label.c_str())));
    SendMessageW(device_combo_, CB_SETITEMDATA, static_cast<WPARAM>(item_index), static_cast<LPARAM>(index));
  }

  if (!adapters_.empty()) {
    SendMessageW(device_combo_, CB_SETCURSEL, 0, 0);
  }
}

void LauncherWindow::updateStartButton() {
  const bool can_start = selectedGameIndex() >= 0 && selectedAdapterIndex() >= 0;
  EnableWindow(start_button_, can_start ? TRUE : FALSE);

  if (!can_start) {
    updateStatusLabel(L"Select a game, device profile, adaptive bias, and style prompt.");
    return;
  }

  const auto snapshot = this->snapshot();
  const auto launch_request = buildLaunchRequest();
  std::wstring status = L"Adaptive: " + adaptive::FormatAdaptiveDecisionLabel(currentAdaptiveDecision());
  if (const auto* profile = currentCompatibilityProfile(); profile != nullptr) {
    status += L" | Compatibility: " + compatibility::FormatCompatibilityLabel(*profile);
  }

  if (snapshot.effective_backend_kind == L"diagnostic_remaster") {
    status += L" | Render: Diagnostic Remaster (CPU, prompt recorded only)";
  } else if (snapshot.effective_backend_kind == L"openvino" || snapshot.effective_backend_kind == L"openvino_genai") {
    const bool pipeline_directory = snapshot.effective_backend_kind == L"openvino_genai";
    status += L" | Render: OpenVINO";
    if (pipeline_directory) {
      status += L" Pipeline";
    }
    if (!snapshot.effective_accelerator_device.empty()) {
      status += L" [" + snapshot.effective_accelerator_device + L"]";
    }
    if (snapshot.effective_style_prompt_mode == L"recorded_only") {
      status += L" (prompt recorded only)";
    } else if (snapshot.effective_style_prompt_mode == L"applied") {
      status += L" (prompt applied)";
    }
    if (pipeline_directory) {
      if (snapshot.effective_artifact_ready) {
        status += L" | Pipeline: ready";
      } else if (!snapshot.effective_artifact_issue.empty()) {
        status += L" | Pipeline: " + snapshot.effective_artifact_issue;
        if (!snapshot.effective_artifact_path.empty()) {
          status += L" [" + std::filesystem::path(snapshot.effective_artifact_path).filename().wstring() + L"]";
        }
      }
    }
  } else if (snapshot.effective_backend_kind == L"tensorrt") {
    status += L" | Render: TensorRT";
  } else if (snapshot.effective_backend_kind == L"cpu") {
    status += L" | Render: CPU ONNX";
  } else if (snapshot.effective_pipeline_mode == L"bypass") {
    status += L" | Render: Bypass";
  } else if (snapshot.effective_pipeline_mode == L"baseline") {
    status += L" | Render: Baseline";
  } else if (!snapshot.effective_pipeline_mode.empty()) {
    status += L" | Render: AI Output";
  }
  if (snapshot.effective_present_mode == L"compare-vertical") {
    status += L" | Layout: Original top / Processed bottom";
  }
  if (launch_request.capture_source == L"game-window") {
    status += L" | Capture: Game Window";
  }

  if (const auto* profile = currentCompatibilityProfile();
      profile != nullptr && !profile->notes_slug.empty() &&
      profile->notes_slug != L"heroes-iv-openvino-auto") {
    status += L" | note=" + profile->notes_slug;
    }

  updateStatusLabel(status);
}

void LauncherWindow::updateStatusLabel(const std::wstring& text) {
  SetWindowTextW(status_label_, text.c_str());
}

int LauncherWindow::selectedGameIndex() const {
  if (game_combo_ == nullptr) {
    return -1;
  }
  const int selection = static_cast<int>(SendMessageW(game_combo_, CB_GETCURSEL, 0, 0));
  if (selection == CB_ERR) {
    return -1;
  }
  return static_cast<int>(SendMessageW(game_combo_, CB_GETITEMDATA, static_cast<WPARAM>(selection), 0));
}

int LauncherWindow::selectedAdapterIndex() const {
  if (device_combo_ == nullptr) {
    return -1;
  }
  const int selection = static_cast<int>(SendMessageW(device_combo_, CB_GETCURSEL, 0, 0));
  if (selection == CB_ERR) {
    return -1;
  }
  return static_cast<int>(SendMessageW(device_combo_, CB_GETITEMDATA, static_cast<WPARAM>(selection), 0));
}

const config::ConfiguredGame* LauncherWindow::selectedGame() const {
  const int index = selectedGameIndex();
  if (index < 0 || index >= static_cast<int>(games_.size())) {
    return nullptr;
  }
  return &games_[static_cast<std::size_t>(index)];
}

const gpu::GpuAdapterEntry* LauncherWindow::selectedAdapter() const {
  const int index = selectedAdapterIndex();
  if (index < 0 || index >= static_cast<int>(adapters_.size())) {
    return nullptr;
  }
  return &adapters_[static_cast<std::size_t>(index)];
}

std::wstring LauncherWindow::currentOverrideMode() const {
  if (override_combo_ == nullptr) {
    return L"auto";
  }

  const int selection = static_cast<int>(SendMessageW(override_combo_, CB_GETCURSEL, 0, 0));
  if (selection == CB_ERR || selection < 0 || selection >= static_cast<int>(std::size(kOverrideModes))) {
    return L"auto";
  }

  return kOverrideModes[selection];
}

adaptive::AdaptiveDecision LauncherWindow::currentAdaptiveDecision() const {
  const auto* game = selectedGame();
  const auto* adapter = selectedAdapter();
  if (game == nullptr || adapter == nullptr) {
    return {};
  }

  return adaptive::ResolveAdaptiveDecision(*game, *adapter, adaptive_rules_, currentOverrideMode());
}

const compatibility::CompatibilityProfile* LauncherWindow::currentCompatibilityProfile() const {
  const auto* game = selectedGame();
  if (game == nullptr) {
    return nullptr;
  }

  return compatibility::FindCompatibilityProfileByGameId(compatibility_profiles_, game->id);
}

std::wstring LauncherWindow::currentStylePrompt() const {
  const int length = GetWindowTextLengthW(style_prompt_edit_);
  std::wstring buffer(static_cast<std::size_t>(length + 1), L'\0');
  if (length > 0) {
    GetWindowTextW(style_prompt_edit_, buffer.data(), length + 1);
  }
  buffer.resize(static_cast<std::size_t>(length));
  return buffer;
}

std::filesystem::path LauncherWindow::activeSessionPath() const {
  if (!runtime_exe_path_.empty()) {
    return runtime_exe_path_.parent_path().parent_path() / "session" / "active-session.json";
  }

  std::wstring module_path(MAX_PATH, L'\0');
  const DWORD written = GetModuleFileNameW(nullptr, module_path.data(), static_cast<DWORD>(module_path.size()));
  module_path.resize(written);
  return std::filesystem::path(module_path).parent_path().parent_path() / "session" / "active-session.json";
}

session::SessionLaunchRequest LauncherWindow::buildLaunchRequest() const {
  session::SessionLaunchRequest request;
  const auto decision = currentAdaptiveDecision();
  const auto* compatibility_profile = currentCompatibilityProfile();

  const auto* game = selectedGame();
  if (game != nullptr) {
    request.game_id = game->id;
    request.game_title = game->display_name;
    request.exe_path = game->exe_path;
    request.working_dir = game->working_dir;
    request.launch_args = game->launch_args;
    request.capture_source = game->capture_source.empty() ? L"desktop" : game->capture_source;
    request.backend = game->preferred_backend.empty() ? L"auto" : game->preferred_backend;
    request.game_pace_class = decision.pace_class.empty() ? game->pace_class : decision.pace_class;
  }

  const auto* adapter = selectedAdapter();
  if (adapter != nullptr) {
    request.gpu_display_name = adapter->display_name;
    request.gpu_quality_tier = adapter->quality_tier;
    request.gpu_execution_lane = decision.execution_lane.empty() ? adapter->execution_lane : decision.execution_lane;
  }

  request.override_mode = decision.override_mode.empty() ? currentOverrideMode() : decision.override_mode;
  request.effective_pipeline_mode = decision.pipeline_mode.empty() ? L"baseline" : decision.pipeline_mode;
  request.effective_provider = decision.provider.empty() ? L"baseline" : decision.provider;
  request.effective_profile_tier = decision.profile_tier.empty() ? request.gpu_quality_tier : decision.profile_tier;
  request.present_mode = L"compare-vertical";
  request.adaptive_reason = decision.adaptive_reason;
  request.adaptive_source = adaptive_rules_.empty() ? L"resolver-fallback" : L"adaptive-rules";
  request.allow_runtime_downgrade = decision.allow_runtime_downgrade;
  request.adaptive_target_min_fps = decision.target_min_fps;
  request.adaptive_max_latency_ms = decision.max_latency_ms;
  request.style_prompt = currentStylePrompt();
  request.inference_config_path =
    (inference_profiles_path_.empty() ? default_inference_config_path_for(runtime_exe_path_) : inference_profiles_path_).wstring();
  request.accelerator_config_path =
    (accelerator_profiles_path_.empty() ? default_accelerator_config_path_for(runtime_exe_path_)
                                        : accelerator_profiles_path_)
      .wstring();
  request.runtime_duration_ms = 0;

  if (compatibility_profile != nullptr) {
    request.compatibility_profile_id = compatibility_profile->profile_id;
    request.support_tier = compatibility_profile->support_tier;
    request.validation_lane = compatibility_profile->validation_lane;
    request.wrapper_hint = compatibility_profile->wrapper_hint;
    request.notes_slug = compatibility_profile->notes_slug;
    request.effective_pipeline_mode = choose_value(
      compatibility_profile->preferred_pipeline_mode,
      request.effective_pipeline_mode);
    request.effective_provider = choose_value(
      compatibility_profile->preferred_provider,
      request.effective_provider);
    request.effective_profile_tier = choose_value(
      compatibility_profile->preferred_profile_tier,
      request.effective_profile_tier);
    request.capture_source = choose_value(
      compatibility_profile->capture_source_override,
      request.capture_source.empty() ? L"desktop" : request.capture_source);
    request.backend = choose_value(
      compatibility_profile->preferred_backend,
      request.backend.empty() ? L"auto" : request.backend);

    if (request.effective_pipeline_mode == L"bypass") {
      request.effective_provider = L"bypass";
      request.effective_profile_tier = L"safe";
    } else if (request.effective_pipeline_mode == L"baseline") {
      request.effective_provider = request.effective_provider.empty() ? L"baseline" : request.effective_provider;
    }
  }

  return request;
}

void LauncherWindow::loadAdaptiveRules() {
  adaptive_rules_.clear();
  if (adaptive_rules_path_.empty() || !std::filesystem::exists(adaptive_rules_path_)) {
    return;
  }

  adaptive_rules_ = adaptive::LoadAdaptiveRules(adaptive_rules_path_.wstring());
}

void LauncherWindow::loadCompatibilityProfiles() {
  compatibility_profiles_.clear();
  if (compatibility_profiles_path_.empty() || !std::filesystem::exists(compatibility_profiles_path_)) {
    return;
  }

  compatibility_profiles_ = compatibility::LoadCompatibilityProfiles(compatibility_profiles_path_.wstring());
}

void LauncherWindow::loadInferenceProfiles() {
  inference_profiles_.clear();
  const auto effective_path =
    inference_profiles_path_.empty() ? default_inference_config_path_for(runtime_exe_path_) : inference_profiles_path_;
  if (effective_path.empty() || !std::filesystem::exists(effective_path)) {
    return;
  }

  inference_profiles_ = config::LoadInferenceProfiles(effective_path.wstring());
}

void LauncherWindow::loadAcceleratorProfiles() {
  accelerator_profiles_.clear();
  const auto effective_path =
    accelerator_profiles_path_.empty() ? default_accelerator_config_path_for(runtime_exe_path_) : accelerator_profiles_path_;
  if (effective_path.empty() || !std::filesystem::exists(effective_path)) {
    return;
  }

  accelerator_profiles_ = config::LoadAcceleratorBackendProfiles(effective_path.wstring());
}

}  // namespace defgame::launcher
