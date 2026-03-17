---
phase: 04-adaptive-profiles
plan: 02
subsystem: adaptive-integration
tags: [launcher, session, runtime, benchmark, smoke]
requires:
  - phase: 04-adaptive-profiles
    provides: execution-lane metadata, adaptive rules, and resolver smoke coverage
provides:
  - launcher auto-selection and bounded override bias
  - persisted adaptive session metadata
  - runtime telemetry-driven one-step downgrade behavior
  - benchmark-visible adaptive reporting and end-to-end smoke coverage
affects: [05-game-compatibility, 06-v1-acceptance]
tech-stack:
  added: [launcher adaptive bias control, session adaptive manifest fields, runtime downgrade hook]
  patterns: [override as bias not hardware spoofing, benchmark-visible adaptive events, one-step warmup downgrade]
key-files:
  created:
    - tests/smoke/adaptive_session_policy_smoke.cpp
  modified:
    - CMakeLists.txt
    - src/app/main.cpp
    - src/launcher/main.cpp
    - src/launcher/launcher_window.h
    - src/launcher/launcher_window.cpp
    - src/runtime/runtime_app.h
    - src/runtime/runtime_app.cpp
    - src/session/session_request.h
    - src/session/session_request.cpp
    - src/session/session_orchestrator.h
    - src/session/session_orchestrator.cpp
    - src/tools/benchmark_cli.cpp
key-decisions:
  - "Expose user choice as `auto`, `prefer-speed`, and `prefer-quality` instead of pretending the user can spoof hardware."
  - "Use one bounded warmup downgrade driven by existing frame metrics instead of continuous profile oscillation."
patterns-established:
  - "Adaptive selection is part of the persisted session contract and benchmark JSON, not just launcher UI state."
  - "The CPU-functional development lane can validate truthful downgrade behavior before RTX 4080M validation exists."
requirements-completed: [ADAPT-01, ADAPT-02]
duration: 24 min
completed: 2026-03-17
---

# Phase 4 Plan 2: Adaptive Integration Summary

**Launcher-integrated adaptive policy, persisted session metadata, and telemetry-aware downgrade reporting**

## Performance

- **Duration:** 24 min
- **Completed:** 2026-03-17
- **Tasks:** 3
- **Files modified:** 13

## Accomplishments

- Added launcher-side adaptive auto-selection and a small bounded override surface (`auto`, `prefer-speed`, `prefer-quality`) without redesigning the shell.
- Persisted `effective_pipeline_mode`, `effective_provider`, `effective_profile_tier`, `override_mode`, lane/pace metadata, and downgrade budgets into `active-session.json` and session reports.
- Routed adaptive metadata into runtime and benchmark CLI/config paths, then logged it in benchmark JSON alongside a new `adaptive_runtime_event`.
- Added a one-step warmup downgrade hook that uses the existing FPS/latency telemetry to lower the profile or bypass when the selected adaptive policy is too heavy.
- Added `smoke_adaptive_session_policy`, which exercises launcher/session metadata persistence and a forced benchmark downgrade on the current CPU-functional lane.

## Files Created/Modified

- `src/launcher/launcher_window.h` - Extends launcher state and control surfaces for adaptive bias and effective policy preview.
- `src/launcher/launcher_window.cpp` - Resolves adaptive policy before launch, previews it in the UI, and persists it into session requests.
- `src/launcher/main.cpp` - Adds adaptive rules and override CLI support plus richer smoke dump output.
- `src/session/session_request.h` - Declares persisted adaptive session metadata.
- `src/session/session_request.cpp` - Writes adaptive metadata into `active-session.json`.
- `src/session/session_orchestrator.h` - Extends session result reporting with effective adaptive fields.
- `src/session/session_orchestrator.cpp` - Passes adaptive policy through runtime CLI and session reports.
- `src/runtime/runtime_app.h` - Stores adaptive lane/pace/budget metadata and downgrade state in `RuntimeConfig`.
- `src/runtime/runtime_app.cpp` - Logs adaptive inputs, applies one bounded downgrade after warmup, and writes adaptive runtime events into benchmark JSON.
- `src/app/main.cpp` - Adds runtime CLI flags for adaptive metadata and downgrade budgets.
- `src/tools/benchmark_cli.cpp` - Adds benchmark CLI support for adaptive metadata and downgrade budgets.
- `tests/smoke/adaptive_session_policy_smoke.cpp` - Verifies launcher/session adaptive persistence and benchmark downgrade reporting.
- `CMakeLists.txt` - Registers the new end-to-end adaptive smoke target.

## Decisions Made

- Kept benchmark and launcher on the same adaptive metadata contract so later compatibility work can compare both surfaces directly.
- Implemented downgrade as a single corrective step instead of a live controller, which keeps behavior understandable on the current Ultra9 machine.

## Deviations from Plan

- The runtime downgrade currently uses the runtime's existing profile ladder (`ultra -> high -> balanced -> safe -> bypass`); it does not yet incorporate per-game special-case downgrade ladders.

## Issues Encountered

- The new end-to-end smoke had to stay lane-agnostic enough to pass on the current `cpu-functional` machine while still proving that override metadata changes the effective decision.

## User Setup Required

- On the current Ultra9 machine, manual validation should focus on truthful `cpu-functional` behavior, not real-time RTX quality.
- Later, on the 4080M machine, rerun the same launcher and benchmark flows to validate `tensorrt` promotion with local model artifacts.

## Next Phase Readiness

- Phase 4 adaptive requirements are now satisfied in code, persisted metadata, runtime telemetry, and smoke coverage.
- Phase 5 can focus on title-specific compatibility work instead of still guessing what profile was active during a session.

---
*Phase: 04-adaptive-profiles*
*Completed: 2026-03-17*
