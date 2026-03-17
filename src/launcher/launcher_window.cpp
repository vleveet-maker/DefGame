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
  kStylePromptEditId = 1003,
  kStartButtonId = 1004,
  kStatusLabelId = 1005,
};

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
    360,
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
  updateStatusLabel(L"Select a game, device profile, and style prompt.");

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
}

void LauncherWindow::setSessionReportPath(std::filesystem::path session_report_path) {
  session_report_path_ = std::move(session_report_path);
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

  const int game_index = selectedGameIndex();
  if (game_index >= 0 && game_index < static_cast<int>(games_.size())) {
    state.selected_game_id = games_[static_cast<std::size_t>(game_index)].id;
  }

  const int adapter_index = selectedAdapterIndex();
  if (adapter_index >= 0 && adapter_index < static_cast<int>(adapters_.size())) {
    state.selected_quality_tier = adapters_[static_cast<std::size_t>(adapter_index)].quality_tier;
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
      if ((control_id == kGameComboId || control_id == kDeviceComboId) && notify_code == CBN_SELCHANGE) {
        updateStartButton();
        updateStatusLabel(L"Selection updated.");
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
    L"Style Prompt",
    WS_CHILD | WS_VISIBLE,
    24,
    104,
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
    128,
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
    180,
    420,
    24,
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
    220,
    120,
    36,
    window_handle_,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kStartButtonId)),
    instance_,
    nullptr);
}

void LauncherWindow::populateControls() {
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

  const auto* game = selectedGame();
  if (game != nullptr) {
    request.game_id = game->id;
    request.game_title = game->display_name;
    request.exe_path = game->exe_path;
    request.working_dir = game->working_dir;
    request.launch_args = game->launch_args;
    request.capture_source = game->capture_source.empty() ? L"desktop" : game->capture_source;
    request.backend = game->preferred_backend.empty() ? L"auto" : game->preferred_backend;
  }

  const auto* adapter = selectedAdapter();
  if (adapter != nullptr) {
    request.gpu_display_name = adapter->display_name;
    request.gpu_quality_tier = adapter->quality_tier;
  }

  request.style_prompt = currentStylePrompt();
  return request;
}

}  // namespace defgame::launcher
