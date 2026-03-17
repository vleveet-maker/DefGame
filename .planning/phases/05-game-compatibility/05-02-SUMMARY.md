---
phase: 05-game-compatibility
plan: 02
subsystem: compatibility-surface
tags: [game-compatibility, launcher, docs, smoke]
requires:
  - phase: 05-game-compatibility
    plan: 01
    provides: compatibility catalog, compatibility probe, session metadata
provides:
  - launcher compatibility hints before session start
  - support matrix generator CLI
  - generated docs/COMPATIBILITY.md for MVP games
  - deterministic smoke coverage for the support matrix contract
affects: [06-v1-acceptance]
tech-stack:
  added: [support matrix CLI, compatibility markdown artifact]
  patterns: [launcher uses config-driven compatibility profiles, docs generated from project config, contract smoke for markdown outputs]
key-files:
  created:
    - src/tools/support_matrix_cli.cpp
    - tests/smoke/support_matrix_contract_smoke.cpp
    - docs/COMPATIBILITY.md
  modified:
    - CMakeLists.txt
    - src/launcher/launcher_window.h
    - src/launcher/launcher_window.cpp
    - src/launcher/main.cpp
key-decisions:
  - "Surface compatibility truth in the existing launcher status label instead of redesigning the shell."
  - "Generate docs/COMPATIBILITY.md from config so support claims stay in sync with the executable policy."
  - "Keep TimeShift explicitly diagnostic on Ultra9 until later RTX validation upgrades it."
patterns-established:
  - "Compatibility hints shown to the user come from the same catalog used by session launch and reporting."
  - "Markdown support docs are generated artifacts with smoke protection."
requirements-completed:
  - COMP-01
duration: 19 min
completed: 2026-03-17
---

# Phase 5 Plan 2: Compatibility Surface Summary

**Launcher compatibility hints, a generated support matrix, and smoke coverage for current-machine truthfulness**

## Performance

- **Duration:** 19 min
- **Completed:** 2026-03-17
- **Tasks:** 3
- **Files modified:** 7

## Accomplishments

- Extended the launcher so it loads `config/compatibility_profiles.ini`, applies compatibility overrides to real launch requests, and exposes `support_tier`, `validation_lane`, `wrapper_hint`, and `notes_slug` in launcher state.
- Updated launcher status text to combine `Adaptive:` and `Compatibility:` guidance, so `TimeShift` immediately shows as a `diagnostic-only` / `rtx-acceptance` path while the slower RPG/strategy titles stay in the functional lane.
- Added `defgame_support_matrix`, which reads `config/games.ini` and `config/compatibility_profiles.ini` and writes `docs/COMPATIBILITY.md` with the exact MVP support table.
- Added `smoke_support_matrix_contract`, verifying the generated matrix contains all four MVP games, preserves `diagnostic-only` for `TimeShift`, and keeps `functional-candidate` for the slow titles.

## Files Created/Modified

- `src/launcher/launcher_window.h` - launcher state now carries compatibility metadata.
- `src/launcher/launcher_window.cpp` - launcher loads compatibility profiles, applies launch overrides, and surfaces compatibility text.
- `src/launcher/main.cpp` - adds `--compat-config` and includes compatibility metadata in smoke dumps.
- `src/tools/support_matrix_cli.cpp` - generates a markdown support matrix from project config and optional report directories.
- `docs/COMPATIBILITY.md` - seeded compatibility matrix for the four MVP games.
- `tests/smoke/support_matrix_contract_smoke.cpp` - validates the generated matrix contract.
- `CMakeLists.txt` - registers the support matrix CLI and smoke target.

## Decisions Made

- Reused the existing launcher status label instead of introducing a new control, keeping the shell intentionally lightweight.
- Let `docs/COMPATIBILITY.md` default to "manual validation pending" for slow titles and "RTX validation pending" for `TimeShift` until real probe evidence upgrades those rows.
- Added compatibility fields to launcher smoke dumps so future tests can inspect launcher-facing metadata without UI automation.

## Deviations from Plan

- The generated support matrix currently uses config plus optional report scanning; it does not yet auto-upgrade rows to `supported-functional` without explicit local evidence files, which keeps current-machine claims conservative.

## Issues Encountered

- None beyond normal Windows line-ending warnings during git operations.

## User Setup Required

- Run `defgame_compat_probe` against real local installs to move slow titles from `manual validation pending` to evidence-backed support claims.
- Re-run the same flow on the future `4080M` machine before changing `TimeShift` out of its current diagnostic lane.

## Next Phase Readiness

- Phase 6 can now use `docs/COMPATIBILITY.md`, launcher hints, and compatibility probes as the baseline evidence set for final v1 acceptance.
- The current machine already exposes truthful compatibility posture without pretending unsupported performance.

---
*Phase: 05-game-compatibility*
*Completed: 2026-03-17*
