#include <cstdlib>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

namespace {

struct FakeGameOptions {
  std::filesystem::path ready_file;
};

void print_usage() {
  std::wcerr << L"Usage: fake_game_fixture --ready-file <path>\n";
}

std::optional<FakeGameOptions> parse_args(int argc, wchar_t** argv) {
  FakeGameOptions options;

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

}  // namespace

int wmain(int argc, wchar_t** argv) {
  const auto options = parse_args(argc, argv);
  if (!options) {
    print_usage();
    return EXIT_FAILURE;
  }

  if (!write_ready_file(options->ready_file)) {
    std::wcerr << L"Failed to write ready file.\n";
    return EXIT_FAILURE;
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(250));
  return EXIT_SUCCESS;
}
