---
phase: 04-adaptive-profiles
plan: 01
subsystem: adaptive-foundation
tags: [adaptive-profiles, launcher, gpu, resolver, smoke]
requires:
  - phase: 03-ai-main-path
    provides: explicit pipeline modes, benchmark telemetry, and runtime/provider contracts
provides:
  - execution-lane-aware GPU catalog metadata
  - per-game pacing metadata and lane-specific default profiles
  - editable adaptive policy rules in INI form
  - deterministic adaptive resolver smoke coverage
affects: [04-02, 05-game-compatibility, 06-v1-acceptance]
tech-stack:
  added: [adaptive rules INI, adaptive resolver module, pacing-aware game catalog metadata]
  patterns: [execution lanes instead of raw VRAM only, config-driven policy tables, deterministic smoke fixtures]
key-files:
  created:
    - config/adaptive_rules.ini
    - src/adaptive/profile_resolver.h
    - src/adaptive/profile_resolver.cpp
    - tests/fixtures/adaptive_games.ini
    - tests/fixtures/adaptive_rules.ini
    - tests/smoke/adaptive_profile_resolver_smoke.cpp
  modified:
    - CMakeLists.txt
    - config/games.ini
    - src/config/game_catalog.h
    - src/config/game_catalog.cpp
    - src/gpu/adapter_catalog.h
    - src/gpu/adapter_catalog.cpp
key-decisions:
  - "Treat the current Ultra9 machine as `cpu-functional` and keep NPU support out of scope for this phase."
  - "Use lane + pace + bias rules from `config/adaptive_rules.ini` instead of scattering heuristics through launcher code."
patterns-established:
  - "Adaptive policy is data-driven and smoke-tested before it touches session/runtime UX."
  - "Game pacing is curated metadata, not inferred from live telemetry."
requirements-completed: []
duration: 18 min
completed: 2026-03-17
---

# Phase 4 Plan 1: Adaptive Foundation Summary

**Execution lanes, pacing metadata, editable policy rules, and a deterministic adaptive resolver**

## Performance

- **Duration:** 18 min
- **Completed:** 2026-03-17
- **Tasks:** 3
- **Files modified:** 12

## Accomplishments

- Extended `config/games.ini` and the game catalog loader with `pace_class`, `cpu_profile`, `rtx_profile`, and `allow_bypass_on_cpu` so target titles carry real adaptive metadata.
- Extended the GPU adapter catalog with `execution_lane`, `is_integrated`, and `supports_rtx_path`, keeping visible `quality_tier` labels while adding truthful `cpu-functional`, `integrated-safe`, and `rtx-discrete` policy inputs.
- Added `config/adaptive_rules.ini` plus a standalone `profile_resolver` that computes `pipeline_mode`, `provider`, `profile_tier`, `adaptive_reason`, and runtime downgrade budgets before session launch.
- Added deterministic fixtures and `smoke_adaptive_profile_resolver` to verify `cpu-functional` vs `rtx-discrete` behavior and `fast` vs `slow` game policy choices.

## Files Created/Modified

- `config/adaptive_rules.ini` - Central adaptive policy table keyed by lane, game pace, and override bias.
- `config/games.ini` - Adds pacing and lane-specific profile defaults for the initial target titles.
- `src/config/game_catalog.h` - Declares per-game adaptive metadata fields.
- `src/config/game_catalog.cpp` - Loads and normalizes pacing/profile metadata from INI.
- `src/gpu/adapter_catalog.h` - Adds execution-lane metadata to visible GPU entries.
- `src/gpu/adapter_catalog.cpp` - Derives `rtx-discrete`, `integrated-safe`, and `cpu-functional` from visible adapters.
- `src/adaptive/profile_resolver.h` - Declares adaptive rules and decision contracts.
- `src/adaptive/profile_resolver.cpp` - Loads adaptive rules and resolves effective pipeline/provider/profile outputs.
- `tests/fixtures/adaptive_games.ini` - Provides deterministic `fast` and `slow` game fixtures.
- `tests/fixtures/adaptive_rules.ini` - Provides deterministic lane/bias rules for smoke coverage.
- `tests/smoke/adaptive_profile_resolver_smoke.cpp` - Verifies the adaptive resolver matrix.
- `CMakeLists.txt` - Registers the new resolver smoke and includes the resolver in launcher builds.

## Decisions Made

- Kept the current machine honest by mapping it to `cpu-functional` instead of inventing a new NPU backend.
- Preserved per-game metadata in the catalog and per-lane behavior in a separate rules file so later tuning does not require code changes.

## Deviations from Plan

- `integrated-safe` is currently a conservative lane for non-RTX capable adapters; it is present in rules now even though current development is focused on `cpu-functional`.

## Issues Encountered

- MSVC required explicit wide-character normalization helpers for `iswspace`/`towlower` when normalizing INI-loaded metadata.

## User Setup Required

- If you want to tune adaptive behavior without rebuilding, edit `config/adaptive_rules.ini` and `config/games.ini`.

## Next Phase Readiness

- Launcher/session integration can now consume a deterministic resolver instead of hard-coded tier guesses.
- Runtime telemetry already has the inputs needed for a bounded adaptive downgrade in Plan 2.

---
*Phase: 04-adaptive-profiles*
*Completed: 2026-03-17*
