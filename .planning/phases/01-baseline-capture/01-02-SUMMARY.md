---
phase: 01-baseline-capture
plan: 02
subsystem: telemetry
tags: [telemetry, benchmark, qpc, dxgi, ctest]
requires:
  - phase: 01-baseline-capture
    provides: baseline runtime loop, capture backends, and presenter window
provides:
  - rolling frame metrics tied to capture and present boundaries
  - lightweight live metrics overlay via the viewer window title
  - benchmark CLI with a stable JSON report contract
  - smoke coverage for the metrics pipeline contract
affects: [02-session-shell, 04-adaptive-profiles, 06-v1-acceptance]
tech-stack:
  added: [QueryPerformanceCounter, DXGI frame statistics, JSON benchmark export]
  patterns: [QPC-backed latency fallback, title-bar metrics surface, contract-first smoke testing]
key-files:
  created:
    - src/telemetry/frame_metrics.h
    - src/telemetry/frame_metrics.cpp
    - src/telemetry/metrics_overlay.h
    - src/telemetry/metrics_overlay.cpp
    - src/tools/benchmark_cli.cpp
    - tests/smoke/metrics_pipeline_smoke.cpp
  modified:
    - CMakeLists.txt
    - src/app/main.cpp
    - src/runtime/runtime_app.h
    - src/runtime/runtime_app.cpp
key-decisions:
  - "Keep live metrics lightweight by updating the window title with SetWindowTextW instead of adding a heavy in-frame UI dependency."
  - "Export benchmark data as a small JSON contract with stable keys so later adaptive logic can consume it directly."
  - "Treat QPC timing as the mandatory latency fallback and log the active latency mode when DXGI frame statistics are absent."
patterns-established:
  - "Runtime telemetry hooks measure real capture-to-present work instead of synthetic sleeps."
  - "Smoke tests validate report shape and non-zero throughput rather than hard-coding machine-specific performance numbers."
requirements-completed: [ADAPT-03]
duration: 11 min
completed: 2026-03-16
---

# Phase 1 Plan 2: Telemetry and Benchmark Summary

**Rolling frame telemetry with a lightweight title-bar overlay, benchmark JSON export, and contract-level smoke coverage**

## Performance

- **Duration:** 11 min
- **Started:** 2026-03-16T23:33:47+03:00
- **Completed:** 2026-03-16T23:45:11+03:00
- **Tasks:** 3
- **Files modified:** 10

## Accomplishments
- Added a `FrameMetricsCollector` that records capture and present timing via `QueryPerformanceCounter` and consumes DXGI frame statistics when available.
- Exposed FPS and latency live in the viewer window title and created a hidden benchmark runtime that exports a reusable JSON report.
- Locked the benchmark contract with a dedicated `smoke_metrics_pipeline` test that checks required JSON keys and a non-zero `frame_count`.

## Task Commits

Each task was committed atomically:

1. **Task 1: Add frame metrics and runtime timing hooks** - `5e1db38` (feat)
2. **Task 2: Expose metrics to the user and export benchmark reports** - `c0494ce` (feat)
3. **Task 3: Add smoke coverage for the metrics contract** - `7b90113` (test)

**Plan metadata:** recorded in the phase-1 documentation completion commit.

## Files Created/Modified
- `src/telemetry/frame_metrics.h` - Declares frame samples, snapshots, and the rolling metrics collector API.
- `src/telemetry/frame_metrics.cpp` - Implements QPC timing, DXGI frame statistics capture, rolling aggregation, and latency fallback behavior.
- `src/telemetry/metrics_overlay.h` - Declares the lightweight metrics overlay adapter.
- `src/telemetry/metrics_overlay.cpp` - Updates the DefGame viewer title with backend, FPS, and latency once per second.
- `src/tools/benchmark_cli.cpp` - Runs the baseline runtime in benchmark mode and writes the stable JSON report.
- `src/runtime/runtime_app.h` - Stores benchmark mode, warmup, frame-limit, report-path, and latency-mode state.
- `src/runtime/runtime_app.cpp` - Wires telemetry hooks into the frame loop, emits `latency_mode=...`, updates the overlay, and writes benchmark reports.
- `src/app/main.cpp` - Enables the metrics overlay by default in debug builds for faster local inspection.
- `tests/smoke/metrics_pipeline_smoke.cpp` - Launches the benchmark CLI and validates report shape plus non-zero throughput.
- `CMakeLists.txt` - Registers the benchmark executable and the telemetry smoke test in CTest.

## Decisions Made

- Kept the phase-1 overlay intentionally minimal so telemetry stays visible without pulling in DirectWrite, ImGui, or any heavy UI/rendering dependency.
- Anchored the benchmark contract to a file-based JSON report because later adaptive-profile and acceptance work will need a stable machine-readable artifact.

## Deviations from Plan

None - plan executed exactly as written.

## Issues Encountered

- Running `ctest` in parallel with a CMake reconfigure produced a transient `No tests were found!!!`; rerunning after configure completed confirmed that both smoke tests were registered and passing.

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness

- Phase 1 now has measurable FPS and latency telemetry for both live sessions and repeatable benchmark runs.
- Session-shell planning can proceed with a stable baseline runtime and a metrics contract ready for GPU/game-specific tuning in later phases.

---
*Phase: 01-baseline-capture*
*Completed: 2026-03-16*
