---
phase: 01-baseline-capture
plan: 01
subsystem: runtime
tags: [d3d11, dxgi, wgc, win32, ctest]
requires: []
provides:
  - baseline D3D11 runtime shell with CLI entrypoint
  - WGC-first capture backend selector with DXGI fallback
  - flip-model presenter and runtime boot smoke coverage
affects: [01-02, 02-session-shell, 03-ai-main-path]
tech-stack:
  added: [CMake, CTest, D3D11, DXGI, Windows Graphics Capture]
  patterns: [Win32 runtime bootstrap, GPU-resident frame packets, WGC-first backend fallback]
key-files:
  created:
    - src/capture/capture_backend.h
    - src/capture/capture_backend.cpp
    - src/presentation/presenter.h
    - src/presentation/presenter.cpp
    - tests/smoke/runtime_boot_smoke.cpp
  modified:
    - CMakeLists.txt
    - src/app/main.cpp
    - src/runtime/runtime_app.h
    - src/runtime/runtime_app.cpp
key-decisions:
  - "Use a standalone Win32 viewer window as the baseline presentation surface instead of hooking into the game process in phase 1."
  - "Prefer Windows Graphics Capture and fall back to DXGI duplication so the runtime can bootstrap on more desktop setups."
patterns-established:
  - "Capture backends implement ICaptureBackend and return GPU-resident FramePacket objects."
  - "The runtime loop owns device creation, backend selection, and presentation while capture and presenter stay modular."
requirements-completed: [PIPE-01]
duration: 7 min
completed: 2026-03-16
---

# Phase 1 Plan 1: Baseline Runtime Summary

**D3D11 baseline runtime with WGC-first capture selection, DXGI fallback, and a flip-model DefGame viewer window**

## Performance

- **Duration:** 7 min
- **Started:** 2026-03-16T23:23:22+03:00
- **Completed:** 2026-03-16T23:30:42+03:00
- **Tasks:** 3
- **Files modified:** 9

## Accomplishments
- Bootstrapped a native `defgame_app` executable with CLI flags for source selection, backend selection, duration, and metrics overlay toggling.
- Added a shared capture backend contract with WGC as the preferred path and DXGI duplication as the fallback path.
- Shipped a dedicated flip-model presenter window titled `DefGame Baseline Output` and a deterministic runtime smoke test.

## Task Commits

Each task was committed atomically:

1. **Task 1: Bootstrap the native runtime and smoke-test scaffold** - `0dbdc9f` (feat)
2. **Task 2: Implement the capture backend selector with WGC primary and DXGI fallback** - `f044be5` (feat)
3. **Task 3: Add the flip-model presenter and baseline session loop** - `5305bca` (feat)

**Plan metadata:** recorded in the phase-1 documentation completion commit.

## Files Created/Modified
- `CMakeLists.txt` - Defines the native build, enables CTest, and registers the runtime smoke target.
- `src/app/main.cpp` - Parses the baseline CLI contract used by both manual runs and smoke coverage.
- `src/runtime/runtime_app.h` - Defines `RuntimeConfig` and the runtime application shell.
- `src/runtime/runtime_app.cpp` - Creates the D3D11 device, Win32 viewer window, backend selection flow, and present loop.
- `src/capture/capture_backend.h` - Declares capture backend interfaces, frame packets, and backend kinds.
- `src/capture/capture_backend.cpp` - Implements WGC-first and DXGI-duplication capture paths, including synthetic test-window mode.
- `src/presentation/presenter.h` - Declares the flip-model presenter wrapper.
- `src/presentation/presenter.cpp` - Initializes the swap chain and presents captured textures in the DefGame window.
- `tests/smoke/runtime_boot_smoke.cpp` - Launches the runtime and asserts the CLI/session contract plus baseline log markers.

## Decisions Made

- Used a standalone viewer window for phase 1 so capture/present behavior can be validated before any game-injection or AI complexity is introduced.
- Kept captured frames GPU-resident across backend and presenter boundaries to preserve a clean baseline for later low-latency AI work.

## Deviations from Plan

None - plan executed exactly as written.

## Issues Encountered

- The machine initially lacked `cmake` and MSVC build tools; installing CMake and Visual Studio 2022 Build Tools resolved native configure/build failures and unblocked the runtime work.

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness

- Baseline capture and presentation are green, observable, and smoke-tested.
- Plan `01-02` can build on this runtime to add measurable FPS and latency telemetry without reworking the capture stack.

---
*Phase: 01-baseline-capture*
*Completed: 2026-03-16*
