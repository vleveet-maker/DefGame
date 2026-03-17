---
phase: 05-game-compatibility
plan: 01
subsystem: compatibility-foundation
tags: [game-compatibility, session, probe, smoke]
requires:
  - phase: 04-adaptive-profiles
    provides: adaptive execution lanes, pace classes, launcher/session contracts
provides:
  - per-game compatibility profiles with support tiers and wrapper hints
  - compatibility metadata in active-session and session report artifacts
  - a repeatable compatibility probe CLI
  - deterministic smoke coverage for compatibility evidence reports
affects: [05-02, 06-v1-acceptance]
tech-stack:
  added: [compatibility profile INI, compatibility catalog module, compatibility probe CLI]
  patterns: [config-driven support tiers, machine-readable evidence reports, fake-game compatibility smoke]
key-files:
  created:
    - config/compatibility_profiles.ini
    - src/compatibility/compatibility_catalog.h
    - src/compatibility/compatibility_catalog.cpp
    - src/tools/compatibility_probe.cpp
    - tests/fixtures/compatibility_profiles.ini
    - tests/smoke/compatibility_probe_smoke.cpp
  modified:
    - CMakeLists.txt
    - config/games.ini
    - src/session/session_request.h
    - src/session/session_request.cpp
    - src/session/session_orchestrator.h
    - src/session/session_orchestrator.cpp
key-decisions:
  - "Keep compatibility policy separate from adaptive policy by introducing config/compatibility_profiles.ini and a dedicated loader."
  - "Record compatibility metadata in session artifacts so later tooling and docs do not depend on launcher text scraping."
  - "Use a standalone defgame_compat_probe CLI plus fake-game smoke instead of blocking Phase 5 on real game installs."
patterns-established:
  - "Compatibility support is data-driven and reportable."
  - "Probe evidence can be regenerated from config + runtime path."
requirements-completed: []
duration: 24 min
completed: 2026-03-17
---

# Phase 5 Plan 1: Compatibility Foundation Summary

**Per-game compatibility profiles, session metadata, a repeatable probe CLI, and smoke coverage**

## Performance

- **Duration:** 24 min
- **Completed:** 2026-03-17
- **Tasks:** 3
- **Files modified:** 12

## Accomplishments

- Added `config/compatibility_profiles.ini` plus `src/compatibility/compatibility_catalog.*` so `TimeShift`, `Icewind Dale II`, `Might and Magic VII`, and `Heroes IV` now have explicit `support_tier`, `validation_lane`, `wrapper_hint`, and preferred compatibility defaults.
- Extended `SessionLaunchRequest`, `active-session.json`, and launcher session reports with `compatibility_profile_id`, `support_tier`, `validation_lane`, `wrapper_hint`, `notes_slug`, `compatibility_evidence_path`, and `failure_reason`.
- Added `defgame_compat_probe`, which resolves a target game, adapter lane, adaptive decision, and compatibility profile into a repeatable launch/report flow.
- Added `tests/fixtures/compatibility_profiles.ini` and `smoke_compatibility_probe` using `fake_game_fixture`, proving the compatibility report contract without requiring real game binaries in CI.

## Files Created/Modified

- `config/compatibility_profiles.ini` - source of truth for game-specific support tiers, wrapper hints, and preferred launch behavior.
- `src/compatibility/compatibility_catalog.h` - compatibility profile type and lookup APIs.
- `src/compatibility/compatibility_catalog.cpp` - INI loader and compatibility label formatting.
- `src/session/session_request.h` - compatibility metadata added to the session contract.
- `src/session/session_request.cpp` - compatibility metadata serialized into `active-session.json`.
- `src/session/session_orchestrator.h` - session launch result now tracks compatibility and failure metadata.
- `src/session/session_orchestrator.cpp` - session report now includes compatibility fields and explicit launch failure reasons.
- `src/tools/compatibility_probe.cpp` - standalone CLI for repeatable compatibility evidence reports.
- `tests/fixtures/compatibility_profiles.ini` - deterministic compatibility fixture for smoke coverage.
- `tests/smoke/compatibility_probe_smoke.cpp` - validates compatibility report/session report metadata.
- `CMakeLists.txt` - registers `defgame_compat_probe` and `smoke_compatibility_probe`.

## Decisions Made

- Chose `bypass` as the current-machine diagnostic default for `TimeShift` so the project does not imply unsupported shooter performance on `Ultra9`.
- Added a synthetic `cpu-functional` adapter fallback in the probe so smoke execution stays deterministic even if DXGI enumeration is unexpectedly empty.
- Stored `failure_reason` in session reports to make compatibility evidence auditable when launch/runtime startup fails.

## Deviations from Plan

- `defgame_launcher` was linked against the compatibility catalog early in `CMakeLists.txt` so Wave 2 can consume the new module without another target-shape refactor.

## Issues Encountered

- The phase executor toggled `workflow._auto_chain_active` in `.planning/config.json` as part of manual execute-phase startup. That file is left out of task commits because it is run-state, not product behavior.

## User Setup Required

- For real compatibility acceptance, install the target games locally and set real `exe_path` / `working_dir` values in `config/games.ini`.
- Keep `dgVoodoo2` and `cnc-ddraw` available outside the repo for manual validation when a profile's `wrapper_hint` recommends it.

## Next Phase Readiness

- Launcher UX can now surface compatibility metadata instead of inventing free-form hints.
- A support matrix generator can reuse `config/compatibility_profiles.ini` and `defgame_compat_probe` reports directly.

---
*Phase: 05-game-compatibility*
*Completed: 2026-03-17*
