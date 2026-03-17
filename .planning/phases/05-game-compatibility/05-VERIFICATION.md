---
phase: 05-game-compatibility
verified: 2026-03-17T11:55:00+03:00
status: human_needed
score: 8/8 automated must-haves verified; 1 human requirement gate pending
---

# Phase 5: Game Compatibility — Verification

## Observable Truths

| # | Truth | Status | Evidence |
|---|-------|--------|----------|
| 1 | DefGame can resolve repeatable compatibility profiles for the MVP games | passed | `config/compatibility_profiles.ini`, `src/compatibility/compatibility_catalog.cpp` |
| 2 | Session artifacts preserve compatibility metadata without scraping UI text | passed | `src/session/session_request.cpp`, `src/session/session_orchestrator.cpp`, `smoke_compatibility_probe` |
| 3 | DefGame can produce machine-readable compatibility evidence reports | passed | `src/tools/compatibility_probe.cpp`, `tests/smoke/compatibility_probe_smoke.cpp` |
| 4 | Launcher surfaces honest compatibility guidance before launch | passed | `src/launcher/launcher_window.cpp`, launcher smoke dump in `build/reports/phase5-launcher-state.json` |
| 5 | Support claims are generated from config and evidence-oriented tooling | passed | `src/tools/support_matrix_cli.cpp`, `docs/COMPATIBILITY.md`, `smoke_support_matrix_contract` |
| 6 | TimeShift remains diagnostic on Ultra9 instead of being mislabeled as supported | passed | `config/compatibility_profiles.ini`, `docs/COMPATIBILITY.md`, launcher smoke dump |
| 7 | Slow titles are represented as current-machine functional candidates | passed | `config/compatibility_profiles.ini`, `docs/COMPATIBILITY.md` |
| 8 | At least 2-3 target games are proven stable on real local binaries | human_needed | Current local lane is intentionally narrowed to `Heroes IV`; it has a real probe pass in `build/reports/compat/heroes-iv.json`, while the other target titles are parked with `enabled=false` until this lane is fully tuned |

## Required Artifacts

| Artifact | Expected | Status | Details |
|----------|----------|--------|---------|
| `config/compatibility_profiles.ini` | Per-game support tiers and wrapper hints | passed | Exists with 4 MVP game entries |
| `src/compatibility/compatibility_catalog.cpp` | Compatibility profile loader | passed | Loads profile keys and formats compatibility labels |
| `src/tools/compatibility_probe.cpp` | Repeatable compatibility CLI | passed | Builds and writes evidence JSON |
| `tests/smoke/compatibility_probe_smoke.cpp` | Probe contract smoke | passed | Green in `ctest -L smoke` |
| `src/launcher/launcher_window.cpp` | Launcher compatibility hints | passed | Applies profile overrides and status text |
| `src/tools/support_matrix_cli.cpp` | Support matrix generator | passed | Generates markdown matrix |
| `docs/COMPATIBILITY.md` | Human-readable support matrix | passed | Generated and committed |
| `tests/smoke/support_matrix_contract_smoke.cpp` | Matrix contract smoke | passed | Green in `ctest -L smoke` |

## Key Link Verification

| From | To | Via | Status | Details |
|------|----|-----|--------|---------|
| `src/compatibility/compatibility_catalog.cpp` | `config/compatibility_profiles.ini` | Loader reads support tiers and wrapper hints | passed | Keys `support_tier`, `validation_lane`, `wrapper_hint`, `preferred_pipeline_mode` verified |
| `src/tools/compatibility_probe.cpp` | `src/session/session_orchestrator.cpp` | Probe launches repeatable sessions and records evidence | passed | `Launch`, `session_started`, and `failure_reason` wiring verified |
| `src/session/session_request.cpp` | `src/tools/compatibility_probe.cpp` | Session artifacts preserve compatibility metadata | passed | `compatibility_profile_id`, `support_tier`, `validation_lane`, `wrapper_hint` present |
| `src/launcher/launcher_window.cpp` | `src/compatibility/compatibility_catalog.cpp` | Launcher surfaces support tier and validation lane | passed | `Compatibility:` status text and profile lookup verified |
| `src/tools/support_matrix_cli.cpp` | `docs/COMPATIBILITY.md` | Generator publishes support matrix | passed | Matrix contains all 4 MVP game rows |

## Requirements Coverage

| Requirement | Status | Blocking Issue |
|-------------|--------|----------------|
| `COMP-01` | human_needed | Broader multi-game proof is still pending by design; `Heroes IV` is validated locally, and the other MVP titles are temporarily parked until the current lane is complete |

## Human Verification

Complete the checklist in `.planning/phases/05-game-compatibility/05-USER-SETUP.md`, then verify:

1. `Heroes IV` has produced a report with `session_started=true`.
2. `docs/COMPATIBILITY.md` now lists only enabled local targets, so the active matrix is focused on `Heroes IV`.
3. `Icewind Dale II`, `Might and Magic VII`, and `TimeShift` are intentionally parked until the current lane is finished.
4. `COMP-01` is still open because the original project requirement remains broader than the temporary single-title focus.

## Result

All automated implementation work and smoke validation passed, and `Heroes IV` is now locally validated on the current machine. Phase 5 should still not be marked complete yet because the project requirement still expects broader target coverage, even though the current local workstream is intentionally narrowed to one active game.
