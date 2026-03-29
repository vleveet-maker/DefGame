#include "test_paths.h"

#include "adaptive/profile_resolver.h"
#include "config/game_catalog.h"
#include "gpu/adapter_catalog.h"

#include <windows.h>

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

std::filesystem::path current_directory() {
  std::vector<wchar_t> buffer(MAX_PATH);
  const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
}

const defgame::config::ConfiguredGame* find_game(
  const std::vector<defgame::config::ConfiguredGame>& games,
  std::wstring_view game_id) {
  for (const auto& game : games) {
    if (game.id == game_id) {
      return &game;
    }
  }
  return nullptr;
}

bool assert_equal(std::wstring_view actual, std::wstring_view expected, const char* label) {
  if (actual == expected) {
    return true;
  }

  std::wcerr << L"Mismatch for " << label << L": expected '" << expected << L"' but got '" << actual << L"'.\n";
  return false;
}

}  // namespace

int wmain() {
  const auto fixture_root = defgame::tests::FixtureRoot(current_directory());
  const auto games_path = fixture_root / "adaptive_games.ini";
  const auto rules_path = fixture_root / "adaptive_rules.ini";

  const auto games = defgame::config::LoadGameCatalog(games_path.wstring());
  const auto rules = defgame::adaptive::LoadAdaptiveRules(rules_path.wstring());
  const auto* fast_game = find_game(games, L"fast-title");
  const auto* slow_game = find_game(games, L"slow-title");

  if (fast_game == nullptr || slow_game == nullptr || rules.empty()) {
    std::cerr << "Failed to load adaptive fixtures.\n";
    return EXIT_FAILURE;
  }

  defgame::gpu::GpuAdapterEntry cpu_adapter;
  cpu_adapter.display_name = L"Intel Core Ultra";
  cpu_adapter.quality_tier = L"safe";
  cpu_adapter.execution_lane = L"cpu-functional";

  defgame::gpu::GpuAdapterEntry rtx_adapter;
  rtx_adapter.display_name = L"NVIDIA RTX 4080M";
  rtx_adapter.quality_tier = L"ultra";
  rtx_adapter.execution_lane = L"rtx-discrete";
  rtx_adapter.supports_rtx_path = true;

  const auto cpu_fast_speed =
    defgame::adaptive::ResolveAdaptiveDecision(*fast_game, cpu_adapter, rules, L"prefer-speed");
  if (!assert_equal(cpu_fast_speed.pipeline_mode, L"bypass", "cpu_fast_speed.pipeline_mode") ||
      !assert_equal(cpu_fast_speed.provider, L"bypass", "cpu_fast_speed.provider") ||
      !assert_equal(cpu_fast_speed.profile_tier, L"safe", "cpu_fast_speed.profile_tier")) {
    return EXIT_FAILURE;
  }

  const auto cpu_slow_auto =
    defgame::adaptive::ResolveAdaptiveDecision(*slow_game, cpu_adapter, rules, L"auto");
  if (!assert_equal(cpu_slow_auto.pipeline_mode, L"ai", "cpu_slow_auto.pipeline_mode") ||
      !assert_equal(cpu_slow_auto.provider, L"cpu", "cpu_slow_auto.provider") ||
      !assert_equal(cpu_slow_auto.profile_tier, L"safe", "cpu_slow_auto.profile_tier")) {
    return EXIT_FAILURE;
  }

  const auto rtx_fast_auto =
    defgame::adaptive::ResolveAdaptiveDecision(*fast_game, rtx_adapter, rules, L"auto");
  if (!assert_equal(rtx_fast_auto.pipeline_mode, L"ai", "rtx_fast_auto.pipeline_mode") ||
      !assert_equal(rtx_fast_auto.provider, L"tensorrt", "rtx_fast_auto.provider") ||
      !assert_equal(rtx_fast_auto.profile_tier, L"balanced", "rtx_fast_auto.profile_tier")) {
    return EXIT_FAILURE;
  }

  const auto rtx_fast_quality =
    defgame::adaptive::ResolveAdaptiveDecision(*fast_game, rtx_adapter, rules, L"prefer-quality");
  if (!assert_equal(rtx_fast_quality.profile_tier, L"high", "rtx_fast_quality.profile_tier") ||
      !assert_equal(rtx_fast_quality.adaptive_reason, L"rtx_fast_prefer_quality_lane", "rtx_fast_quality.reason")) {
    return EXIT_FAILURE;
  }

  const auto rtx_slow_quality =
    defgame::adaptive::ResolveAdaptiveDecision(*slow_game, rtx_adapter, rules, L"prefer-quality");
  if (!assert_equal(rtx_slow_quality.profile_tier, L"ultra", "rtx_slow_quality.profile_tier") ||
      !assert_equal(rtx_slow_quality.provider, L"tensorrt", "rtx_slow_quality.provider")) {
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
