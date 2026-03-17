#include "adaptive/profile_resolver.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cwctype>
#include <sstream>
#include <string>
#include <vector>

namespace defgame::adaptive {

namespace {

constexpr std::wstring_view kOverrideAuto = L"auto";
constexpr std::wstring_view kLaneCpuFunctional = L"cpu-functional";
constexpr std::wstring_view kLaneIntegratedSafe = L"integrated-safe";
constexpr std::wstring_view kLaneRtxDiscrete = L"rtx-discrete";
constexpr std::wstring_view kPaceSlow = L"slow";
constexpr std::wstring_view kPipelineBypass = L"bypass";
constexpr std::wstring_view kProviderBypass = L"bypass";

std::wstring read_ini_value(const std::wstring& section, const std::wstring& key, const std::wstring& ini_path) {
  std::vector<wchar_t> buffer(1024, L'\0');
  const DWORD written = GetPrivateProfileStringW(
    section.c_str(),
    key.c_str(),
    L"",
    buffer.data(),
    static_cast<DWORD>(buffer.size()),
    ini_path.c_str());
  return std::wstring(buffer.data(), written);
}

std::vector<std::wstring> load_sections(const std::wstring& ini_path) {
  std::vector<wchar_t> buffer(4096, L'\0');
  DWORD written = 0;
  while (true) {
    written = GetPrivateProfileSectionNamesW(
      buffer.data(),
      static_cast<DWORD>(buffer.size()),
      ini_path.c_str());
    if (written + 2 < buffer.size()) {
      break;
    }
    buffer.resize(buffer.size() * 2, L'\0');
  }

  std::vector<std::wstring> sections;
  const wchar_t* cursor = buffer.data();
  while (*cursor != L'\0') {
    sections.emplace_back(cursor);
    cursor += sections.back().size() + 1;
  }
  return sections;
}

std::wstring trim_wide(std::wstring value) {
  auto is_space = [](wchar_t character) { return std::iswspace(character) != 0; };
  value.erase(value.begin(), std::find_if(value.begin(), value.end(), [&](wchar_t c) { return !is_space(c); }));
  value.erase(std::find_if(value.rbegin(), value.rend(), [&](wchar_t c) { return !is_space(c); }).base(), value.end());
  return value;
}

std::wstring normalize_wide_ascii(std::wstring value) {
  value = trim_wide(std::move(value));
  std::transform(value.begin(), value.end(), value.begin(), [](wchar_t character) {
    return static_cast<wchar_t>(std::towlower(character));
  });
  return value;
}

bool parse_bool(std::wstring_view value) {
  const auto normalized = normalize_wide_ascii(std::wstring(value));
  return normalized == L"1" || normalized == L"true" || normalized == L"yes" || normalized == L"on";
}

int parse_int(std::wstring_view value) {
  const auto normalized = trim_wide(std::wstring(value));
  if (normalized.empty()) {
    return 0;
  }
  return std::stoi(normalized);
}

double parse_double(std::wstring_view value) {
  const auto normalized = trim_wide(std::wstring(value));
  if (normalized.empty()) {
    return 0.0;
  }
  return std::stod(normalized);
}

std::vector<std::wstring> split_wide(std::wstring_view value, wchar_t delimiter) {
  std::vector<std::wstring> tokens;
  std::wstring current;
  for (const wchar_t character : value) {
    if (character == delimiter) {
      tokens.push_back(current);
      current.clear();
      continue;
    }
    current.push_back(character);
  }
  tokens.push_back(current);
  return tokens;
}

const AdaptiveRule* find_rule(
  const std::vector<AdaptiveRule>& rules,
  std::wstring_view execution_lane,
  std::wstring_view pace_class,
  std::wstring_view override_mode) {
  for (const auto& rule : rules) {
    if (rule.execution_lane == execution_lane &&
        rule.pace_class == pace_class &&
        rule.override_mode == override_mode) {
      return &rule;
    }
  }

  if (override_mode != kOverrideAuto) {
    for (const auto& rule : rules) {
      if (rule.execution_lane == execution_lane &&
          rule.pace_class == pace_class &&
          rule.override_mode == kOverrideAuto) {
        return &rule;
      }
    }
  }

  return nullptr;
}

std::wstring default_profile_source_for_lane(std::wstring_view execution_lane) {
  if (execution_lane == kLaneRtxDiscrete) {
    return L"rtx_profile";
  }
  if (execution_lane == kLaneIntegratedSafe) {
    return L"default_profile";
  }
  return L"cpu_profile";
}

std::wstring normalize_profile(std::wstring_view profile_tier) {
  const auto normalized = normalize_wide_ascii(std::wstring(profile_tier));
  if (normalized == L"safe" || normalized == L"balanced" || normalized == L"high" || normalized == L"ultra") {
    return normalized;
  }
  return L"safe";
}

std::wstring select_base_profile(
  const config::ConfiguredGame& game,
  std::wstring_view execution_lane,
  std::wstring_view profile_source) {
  const auto source = normalize_wide_ascii(
    std::wstring(profile_source.empty() ? default_profile_source_for_lane(execution_lane) : profile_source));

  if (source == L"cpu_profile") {
    return normalize_profile(game.cpu_profile);
  }
  if (source == L"rtx_profile") {
    return normalize_profile(game.rtx_profile);
  }
  if (source == L"default_profile") {
    return normalize_profile(game.default_profile);
  }

  return normalize_profile(source);
}

int profile_index(std::wstring_view profile_tier) {
  constexpr std::array<std::wstring_view, 4> kProfiles = {L"safe", L"balanced", L"high", L"ultra"};
  for (std::size_t index = 0; index < kProfiles.size(); ++index) {
    if (kProfiles[index] == profile_tier) {
      return static_cast<int>(index);
    }
  }
  return 0;
}

std::wstring adjust_profile(std::wstring_view profile_tier, int adjustment) {
  constexpr std::array<std::wstring_view, 4> kProfiles = {L"safe", L"balanced", L"high", L"ultra"};
  const int next_index = std::clamp(
    profile_index(normalize_profile(profile_tier)) + adjustment,
    0,
    static_cast<int>(kProfiles.size() - 1));
  return std::wstring(kProfiles[static_cast<std::size_t>(next_index)]);
}

AdaptiveDecision fallback_decision(
  const config::ConfiguredGame& game,
  const gpu::GpuAdapterEntry& adapter,
  std::wstring_view override_mode) {
  AdaptiveDecision decision;
  decision.execution_lane = normalize_wide_ascii(
    std::wstring(adapter.execution_lane.empty() ? kLaneCpuFunctional : adapter.execution_lane));
  decision.pace_class = normalize_wide_ascii(std::wstring(game.pace_class.empty() ? kPaceSlow : game.pace_class));
  decision.override_mode = NormalizeAdaptiveOverride(override_mode);
  decision.pipeline_mode = (decision.execution_lane == kLaneCpuFunctional && game.allow_bypass_on_cpu &&
                            decision.pace_class == L"fast" && decision.override_mode == L"prefer-speed")
                             ? L"bypass"
                             : L"ai";
  decision.provider = decision.pipeline_mode == kPipelineBypass
                        ? std::wstring(kProviderBypass)
                        : (decision.execution_lane == kLaneRtxDiscrete ? L"tensorrt" : L"cpu");
  decision.profile_tier = select_base_profile(game, decision.execution_lane, L"");
  decision.adaptive_reason = L"adaptive_rule_missing";
  decision.allow_runtime_downgrade = decision.pace_class == L"fast";
  decision.target_min_fps = decision.pace_class == L"fast" ? 20.0 : 12.0;
  decision.max_latency_ms = decision.pace_class == L"fast" ? 75.0 : 120.0;
  if (decision.pipeline_mode == kPipelineBypass) {
    decision.profile_tier = L"safe";
  }
  return decision;
}

}  // namespace

std::vector<AdaptiveRule> LoadAdaptiveRules(std::wstring_view ini_path_view) {
  const std::wstring ini_path(ini_path_view);
  std::vector<AdaptiveRule> rules;

  for (const auto& section : load_sections(ini_path)) {
    if (!section.starts_with(L"rule.")) {
      continue;
    }

    const auto parts = split_wide(section, L'.');
    if (parts.size() != 4) {
      continue;
    }

    AdaptiveRule rule;
    rule.execution_lane = normalize_wide_ascii(parts[1]);
    rule.pace_class = normalize_wide_ascii(parts[2]);
    rule.override_mode = NormalizeAdaptiveOverride(parts[3]);
    rule.pipeline_mode = normalize_wide_ascii(read_ini_value(section, L"pipeline_mode", ini_path));
    rule.provider = normalize_wide_ascii(read_ini_value(section, L"provider", ini_path));
    rule.profile_source = normalize_wide_ascii(read_ini_value(section, L"profile_source", ini_path));
    rule.profile_adjustment = parse_int(read_ini_value(section, L"profile_adjustment", ini_path));
    rule.allow_runtime_downgrade = parse_bool(read_ini_value(section, L"allow_runtime_downgrade", ini_path));
    rule.target_min_fps = parse_double(read_ini_value(section, L"target_min_fps", ini_path));
    rule.max_latency_ms = parse_double(read_ini_value(section, L"max_latency_ms", ini_path));
    rule.reason = normalize_wide_ascii(read_ini_value(section, L"reason", ini_path));
    rules.push_back(std::move(rule));
  }

  return rules;
}

AdaptiveDecision ResolveAdaptiveDecision(
  const config::ConfiguredGame& game,
  const gpu::GpuAdapterEntry& adapter,
  const std::vector<AdaptiveRule>& rules,
  std::wstring_view override_mode) {
  AdaptiveDecision decision = fallback_decision(game, adapter, override_mode);
  const AdaptiveRule* rule = find_rule(
    rules,
    decision.execution_lane,
    decision.pace_class,
    decision.override_mode);
  if (rule == nullptr) {
    return decision;
  }

  decision.pipeline_mode = rule->pipeline_mode.empty() ? L"ai" : rule->pipeline_mode;
  decision.provider = rule->provider.empty()
                        ? (decision.execution_lane == kLaneRtxDiscrete ? L"tensorrt" : L"cpu")
                        : rule->provider;
  decision.profile_tier = adjust_profile(
    select_base_profile(game, decision.execution_lane, rule->profile_source),
    rule->profile_adjustment);
  decision.adaptive_reason = rule->reason.empty() ? L"adaptive_rule_applied" : rule->reason;
  decision.allow_runtime_downgrade = rule->allow_runtime_downgrade;
  decision.target_min_fps = rule->target_min_fps > 0.0 ? rule->target_min_fps : decision.target_min_fps;
  decision.max_latency_ms = rule->max_latency_ms > 0.0 ? rule->max_latency_ms : decision.max_latency_ms;

  if (decision.pipeline_mode == kPipelineBypass || decision.provider == kProviderBypass) {
    decision.pipeline_mode = std::wstring(kPipelineBypass);
    decision.provider = std::wstring(kProviderBypass);
    decision.profile_tier = L"safe";
  }

  return decision;
}

std::wstring NormalizeAdaptiveOverride(std::wstring_view override_mode) {
  const auto normalized = normalize_wide_ascii(std::wstring(override_mode));
  if (normalized == L"prefer-speed" || normalized == L"prefer-quality") {
    return normalized;
  }
  return std::wstring(kOverrideAuto);
}

std::wstring FormatAdaptiveDecisionLabel(const AdaptiveDecision& decision) {
  std::wostringstream stream;
  stream << decision.pipeline_mode << L"/" << decision.provider << L"/" << decision.profile_tier
         << L" [" << decision.execution_lane << L", " << decision.pace_class;
  if (!decision.override_mode.empty()) {
    stream << L", " << decision.override_mode;
  }
  stream << L"]";
  return stream.str();
}

}  // namespace defgame::adaptive
