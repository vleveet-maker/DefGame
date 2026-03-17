---
phase: 02-session-shell
plan: 01
subsystem: launcher-shell
tags: [launcher, win32, dxgi, ini, ctest]
requires:
  - phase: 01-baseline-capture
    provides: baseline runtime, telemetry overlay, and smoke-tested native build
provides:
  - editable game catalog for target PC titles
  - DXGI-backed adapter catalog with quality tiers
  - dedicated launcher shell with free-form style prompt
  - headless smoke-dump contract for launcher state
affects: [02-02, 03-ai-main-path, 04-adaptive-profiles]
tech-stack:
  added: [Win32 controls, INI config via GetPrivateProfileStringW, DXGI adapter enumeration]
  patterns: [shell-first session flow, config-driven game registry, state-dump smoke contract]
key-files:
  created:
    - config/games.ini
    - src/config/game_catalog.h
    - src/config/game_catalog.cpp
    - src/gpu/adapter_catalog.h
    - src/gpu/adapter_catalog.cpp
    - tests/fixtures/session_catalog.ini
    - tests/smoke/session_shell_boot_smoke.cpp
  modified:
    - CMakeLists.txt
    - src/launcher/launcher_window.h
    - src/launcher/launcher_window.cpp
    - src/launcher/main.cpp
key-decisions:
  - "Keep launcher UX in a separate executable so session setup stays isolated from the runtime hot path."
  - "Use INI-backed game config and DXGI adapter enumeration to avoid adding parser or hardware-probe dependencies."
patterns-established:
  - "Launcher state is machine-checkable through JSON dumps instead of GUI-only behavior."
  - "Device-profile choice is exposed as an honest DefGame quality tier rather than pretending to force OS GPU routing."
requirements-completed: []
duration: 3 min
completed: 2026-03-17
---

# Phase 2 Plan 1: Session Shell Summary

**Launcher shell with editable game catalog, DXGI-derived device profiles, and a headless state-dump smoke path**

## Performance

- **Duration:** 3 min
- **Started:** 2026-03-17T08:47:45+03:00
- **Completed:** 2026-03-17T08:49:27+03:00
- **Tasks:** 3
- **Files modified:** 11

## Accomplishments

- Added `config/games.ini` plus `LoadGameCatalog(...)` so DefGame now has a concrete, editable registry for `TimeShift`, `Icewind Dale II`, `Might and Magic VII`, and `Heroes IV`.
- Added DXGI adapter enumeration with derived `ultra/high/balanced/safe` quality tiers and surfaced those choices in a dedicated `DefGame Launcher` window.
- Added headless launcher-state dumping and `smoke_session_shell_boot` so the shell contract is testable without manual clicks.

## Task Commits

Each task was committed atomically:

1. **Task 1: Add the configured game catalog and GPU adapter/profile catalog** - `4909699` (feat)
2. **Task 2: Build the launcher window and expose headless launcher-state dumping** - `f8a150a` (feat)
3. **Task 3: Add launcher shell smoke coverage and fixture catalog** - `5581385` (test)

## Files Created/Modified

- `config/games.ini` - Defines the editable target-game catalog for the first personal MVP titles.
- `src/config/game_catalog.h` - Declares the `ConfiguredGame` contract used by the launcher.
- `src/config/game_catalog.cpp` - Loads INI-backed game entries with Win32 profile APIs.
- `src/gpu/adapter_catalog.h` - Declares adapter/profile metadata exposed to the shell.
- `src/gpu/adapter_catalog.cpp` - Enumerates DXGI adapters and derives quality tiers from VRAM.
- `src/launcher/launcher_window.h` - Declares launcher shell state and control wiring.
- `src/launcher/launcher_window.cpp` - Builds the Win32 launcher UI with game, device, prompt, and Start controls.
- `src/launcher/main.cpp` - Adds `--catalog-file` and `--smoke-dump-state` for headless shell validation.
- `tests/fixtures/session_catalog.ini` - Provides a deterministic catalog for launcher smoke runs.
- `tests/smoke/session_shell_boot_smoke.cpp` - Validates launcher state shape and free-form prompt exposure.
- `CMakeLists.txt` - Registers the launcher executable and Phase 2 shell smoke test.

## Decisions Made

- Chose a simple Win32 shell instead of a heavier GUI stack to keep latency work and build complexity focused on the runtime.
- Represented GPU choice as a visible quality tier so later adaptive-profile logic can build on the same contract.

## Deviations from Plan

None - plan executed as written.

## Issues Encountered

None of note during wave 1; build and smoke passed once the launcher targets were registered.

## User Setup Required

Real game `exe_path` values in `config/games.ini` still need to be pointed at local installs before launching actual titles.

## Next Phase Readiness

- The launcher shell is in place and machine-checkable.
- Plan `02-02` can now wire real process launch, session manifests, and runtime handoff on top of this shell.

---
*Phase: 02-session-shell*
*Completed: 2026-03-17*
