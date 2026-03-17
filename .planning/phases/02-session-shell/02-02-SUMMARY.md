---
phase: 02-session-shell
plan: 02
subsystem: orchestration
tags: [session, createprocess, job-objects, runtime, ctest]
requires:
  - phase: 02-session-shell
    provides: launcher shell, game catalog, adapter profile selection, and shell smoke coverage
provides:
  - active-session manifest serialization
  - launcher-to-runtime session metadata handoff
  - job-owned game and runtime launch orchestration
  - end-to-end smoke coverage for session launch contracts
affects: [03-ai-main-path, 04-adaptive-profiles, 05-game-compatibility]
tech-stack:
  added: [CreateProcessW, Job Objects, JSON session reports, wide-char runtime CLI]
  patterns: [manifest-before-launch, shell-owned child lifetimes, headless auto-start smoke]
key-files:
  created:
    - src/session/session_request.h
    - src/session/session_request.cpp
    - src/session/session_orchestrator.h
    - src/session/session_orchestrator.cpp
    - tests/fixtures/fake_game.cpp
    - tests/smoke/session_launch_smoke.cpp
  modified:
    - CMakeLists.txt
    - src/app/main.cpp
    - src/runtime/runtime_app.h
    - src/runtime/runtime_app.cpp
    - src/launcher/launcher_window.h
    - src/launcher/launcher_window.cpp
    - src/launcher/main.cpp
key-decisions:
  - "Persist active-session metadata before child launch so later phases can depend on a stable handoff artifact."
  - "Use a Job Object with kill-on-close semantics so the shell owns child process lifetime explicitly."
patterns-established:
  - "Launcher automation uses headless CLI flags instead of UI scripting."
  - "Runtime session metadata is verified through both smoke launch reports and direct stdout markers."
requirements-completed: [SESS-01, SESS-02, SESS-03]
duration: 22 min
completed: 2026-03-17
---

# Phase 2 Plan 2: Session Orchestration Summary

**Session manifest handoff, job-owned game/runtime launch, and end-to-end smoke coverage for launcher automation**

## Performance

- **Duration:** 22 min
- **Started:** 2026-03-17T08:49:28+03:00
- **Completed:** 2026-03-17T09:11:20+03:00
- **Tasks:** 3
- **Files modified:** 13

## Accomplishments

- Added `SessionLaunchRequest`, `WriteActiveSessionJson(...)`, and runtime session CLI fields so the launcher now persists `build/session/active-session.json` before launch and the runtime logs `session_file=`, `session_game_id=`, and `session_profile_tier=`.
- Added `SessionOrchestrator` plus Start-button wiring so the shell can launch the selected game and `defgame_app`, keep both under a Job Object, and emit a stable session report with `session_started`, PIDs, selected game, quality tier, and style prompt.
- Added headless launcher flags (`--auto-start`, `--adapter-index`, `--style-prompt`, `--session-report`) and covered the full flow with `fake_game_fixture` plus `smoke_session_launch`.

## Task Commits

Each task was committed atomically:

1. **Task 1-2: Add session manifest, runtime metadata, and launcher orchestration** - `680f868` (feat)
2. **Task 3: Add end-to-end session launch smoke coverage** - `ef73251` (test)

## Files Created/Modified

- `src/session/session_request.h` - Declares the persisted launch contract shared by launcher and runtime.
- `src/session/session_request.cpp` - Writes the active-session JSON artifact before process launch.
- `src/session/session_orchestrator.h` - Declares the shell-owned session launch API and report shape.
- `src/session/session_orchestrator.cpp` - Launches game and runtime processes, assigns them to a Job Object, and writes the session report.
- `src/app/main.cpp` - Extends the runtime CLI with session-file, game-id, profile-tier, and style-prompt flags.
- `src/runtime/runtime_app.h` - Stores session metadata in `RuntimeConfig`.
- `src/runtime/runtime_app.cpp` - Logs session markers and treats `--duration-ms 0` as an open-ended session.
- `src/launcher/launcher_window.h` - Exposes runtime/report configuration and headless selection helpers.
- `src/launcher/launcher_window.cpp` - Writes `active-session.json` and launches real sessions from the Start button.
- `src/launcher/main.cpp` - Adds headless auto-start/session-report flags for smoke automation.
- `tests/fixtures/fake_game.cpp` - Provides a deterministic child process for session launch tests.
- `tests/smoke/session_launch_smoke.cpp` - Validates the end-to-end report contract and manifest creation.
- `CMakeLists.txt` - Wires the session sources, `fake_game_fixture`, and `smoke_session_launch` targets.

## Decisions Made

- Switched the runtime entrypoint to `wmain` so wide-path and prompt metadata can survive launcher-to-runtime handoff cleanly.
- Kept the launcher report small and contract-first, favoring stable JSON keys over richer but less testable diagnostics.

## Deviations from Plan

None - plan goals were met, though Tasks 1 and 2 landed together in one feature commit because the launcher/runtime handoff is tightly coupled.

## Issues Encountered

- MSVC hit a vexing-parse edge case around `std::filesystem::path(...)` declarations; switching those declarations to brace initialization resolved the compile failure cleanly.

## User Setup Required

None for the fake-game smoke path. For real games, the configured `exe_path` values still need to point at local installs.

## Next Phase Readiness

- Phase 2 requirements are now satisfied through a real launcher-to-runtime start path.
- Phase 3 can build on a stable session manifest, explicit process ownership, and reusable headless launcher automation.

---
*Phase: 02-session-shell*
*Completed: 2026-03-17*
