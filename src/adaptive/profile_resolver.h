#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "config/game_catalog.h"
#include "gpu/adapter_catalog.h"

namespace defgame::adaptive {

struct AdaptiveRule {
  std::wstring execution_lane;
  std::wstring pace_class;
  std::wstring override_mode;
  std::wstring pipeline_mode;
  std::wstring provider;
  std::wstring profile_source;
  int profile_adjustment{0};
  bool allow_runtime_downgrade{false};
  double target_min_fps{0.0};
  double max_latency_ms{0.0};
  std::wstring reason;
};

struct AdaptiveDecision {
  std::wstring execution_lane;
  std::wstring pace_class;
  std::wstring override_mode;
  std::wstring pipeline_mode;
  std::wstring provider;
  std::wstring profile_tier;
  std::wstring adaptive_reason;
  bool allow_runtime_downgrade{false};
  double target_min_fps{0.0};
  double max_latency_ms{0.0};
};

std::vector<AdaptiveRule> LoadAdaptiveRules(std::wstring_view ini_path);
AdaptiveDecision ResolveAdaptiveDecision(
  const config::ConfiguredGame& game,
  const gpu::GpuAdapterEntry& adapter,
  const std::vector<AdaptiveRule>& rules,
  std::wstring_view override_mode);
std::wstring NormalizeAdaptiveOverride(std::wstring_view override_mode);
std::wstring FormatAdaptiveDecisionLabel(const AdaptiveDecision& decision);

}  // namespace defgame::adaptive
