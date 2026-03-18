#include <windows.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string_view>

namespace {

constexpr wchar_t kWindowClassName[] = L"DefGameFakeWindowGameClass";
constexpr wchar_t kWindowTitle[] = L"DefGame Fake Window Game";

struct FakeWindowOptions {
  std::filesystem::path ready_file;
  int duration_ms{4000};
};

void print_usage() {
  std::wcerr << L"Usage: fake_window_game_fixture --ready-file <path> [--duration-ms <int>]\n";
}

std::optional<FakeWindowOptions> parse_args(int argc, wchar_t** argv) {
  FakeWindowOptions options;

  for (int index = 1; index < argc; ++index) {
    const std::wstring_view arg(argv[index]);

    auto require_value = [&](const wchar_t* flag) -> std::optional<std::wstring_view> {
      if (index + 1 >= argc) {
        std::wcerr << L"Missing value for " << flag << L'\n';
        return std::nullopt;
      }
      ++index;
      return std::wstring_view(argv[index]);
    };

    if (arg == L"--ready-file") {
      const auto value = require_value(L"--ready-file");
      if (!value) {
        return std::nullopt;
      }
      options.ready_file = std::filesystem::path(*value);
    } else if (arg == L"--duration-ms") {
      const auto value = require_value(L"--duration-ms");
      if (!value) {
        return std::nullopt;
      }
      options.duration_ms = std::stoi(std::wstring(*value));
    } else {
      std::wcerr << L"Unknown argument: " << arg << L'\n';
      return std::nullopt;
    }
  }

  if (options.ready_file.empty()) {
    return std::nullopt;
  }

  return options;
}

bool write_ready_file(const std::filesystem::path& path) {
  if (path.has_parent_path()) {
    std::filesystem::create_directories(path.parent_path());
  }

  std::ofstream stream(path, std::ios::trunc);
  if (!stream.is_open()) {
    return false;
  }

  stream << "ready\n";
  return stream.good();
}

void paint_scene(HWND window_handle) {
  PAINTSTRUCT paint{};
  HDC device_context = BeginPaint(window_handle, &paint);

  RECT client_rect{};
  GetClientRect(window_handle, &client_rect);

  HBRUSH sky_brush = CreateSolidBrush(RGB(36, 72, 132));
  FillRect(device_context, &client_rect, sky_brush);
  DeleteObject(sky_brush);

  RECT upper_band = client_rect;
  upper_band.bottom = upper_band.top + 120;
  HBRUSH accent_brush = CreateSolidBrush(RGB(210, 184, 92));
  FillRect(device_context, &upper_band, accent_brush);
  DeleteObject(accent_brush);

  HBRUSH field_brush = CreateSolidBrush(RGB(54, 110, 52));
  RECT field_rect = client_rect;
  field_rect.top = 180;
  FillRect(device_context, &field_rect, field_brush);
  DeleteObject(field_brush);

  HPEN line_pen = CreatePen(PS_SOLID, 5, RGB(238, 220, 154));
  HGDIOBJ previous_pen = SelectObject(device_context, line_pen);
  MoveToEx(device_context, 40, 220, nullptr);
  LineTo(device_context, client_rect.right - 40, 260);
  MoveToEx(device_context, 60, 280, nullptr);
  LineTo(device_context, client_rect.right - 60, 360);
  SelectObject(device_context, previous_pen);
  DeleteObject(line_pen);

  SetBkMode(device_context, TRANSPARENT);
  SetTextColor(device_context, RGB(248, 244, 216));
  HFONT font = CreateFontW(36, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
  HGDIOBJ previous_font = SelectObject(device_context, font);
  TextOutW(device_context, 42, 36, L"FAKE WINDOW GAME", 16);
  TextOutW(device_context, 48, 92, L"Window capture smoke fixture", 27);
  SelectObject(device_context, previous_font);
  DeleteObject(font);

  EndPaint(window_handle, &paint);
}

LRESULT CALLBACK fake_window_proc(HWND window_handle, UINT message, WPARAM wparam, LPARAM lparam) {
  switch (message) {
    case WM_PAINT:
      paint_scene(window_handle);
      return 0;
    case WM_TIMER:
      DestroyWindow(window_handle);
      return 0;
    case WM_CLOSE:
      DestroyWindow(window_handle);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      return DefWindowProcW(window_handle, message, wparam, lparam);
  }
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  const auto options = parse_args(argc, argv);
  if (!options) {
    print_usage();
    return EXIT_FAILURE;
  }

  const HINSTANCE instance = GetModuleHandleW(nullptr);
  WNDCLASSW window_class{};
  window_class.lpfnWndProc = fake_window_proc;
  window_class.hInstance = instance;
  window_class.lpszClassName = kWindowClassName;
  window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
  window_class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  RegisterClassW(&window_class);

  HWND window_handle = CreateWindowExW(
    0,
    kWindowClassName,
    kWindowTitle,
    WS_OVERLAPPEDWINDOW | WS_VISIBLE,
    160,
    120,
    900,
    700,
    nullptr,
    nullptr,
    instance,
    nullptr);
  if (window_handle == nullptr) {
    std::wcerr << L"Failed to create fake window game.\n";
    return EXIT_FAILURE;
  }

  ShowWindow(window_handle, SW_SHOW);
  UpdateWindow(window_handle);
  SetTimer(window_handle, 1, static_cast<UINT>(options->duration_ms), nullptr);

  if (!write_ready_file(options->ready_file)) {
    std::wcerr << L"Failed to write ready file.\n";
    return EXIT_FAILURE;
  }

  MSG message{};
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }

  return EXIT_SUCCESS;
}
