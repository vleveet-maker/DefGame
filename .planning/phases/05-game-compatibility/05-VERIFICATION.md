---
phase: 05-game-compatibility
verified: 2026-03-18T10:55:44+03:00
status: human_needed
score: 8/8 automated must-haves verified; compare topology passed, and the old diagnostic lane is gone, but visible real enhancement is still blocked by missing external model deployment
---

# Phase 5: Game Compatibility — Verification

## Observable Truths

| # | Truth | Status | Evidence |
|---|-------|--------|----------|
| 1 | DefGame can resolve repeatable compatibility profiles for the MVP games | passed | `config/compatibility_profiles.ini`, `src/compatibility/compatibility_catalog.cpp` |
| 2 | Session artifacts preserve compatibility metadata without scraping UI text | passed | `src/session/session_request.cpp`, `src/session/session_orchestrator.cpp`, `smoke_compatibility_probe` |
| 3 | DefGame can produce machine-readable compatibility evidence reports | passed | `src/tools/compatibility_probe.cpp`, `tests/smoke/compatibility_probe_smoke.cpp` |
| 4 | Launcher surfaces honest compatibility guidance before launch and labels the current Ultra9 lane as an `OpenVINO` contract or explicit fallback instead of prompt-driven diffusion | passed | `src/launcher/launcher_window.cpp`, launcher smoke dump in `build/reports/phase5-launcher-state.json` |
| 5 | Support claims are generated from config and evidence-oriented tooling, and the matrix now documents the current local lane as `OpenVINO` with explicit fallback when the model artifact is missing | passed | `src/tools/support_matrix_cli.cpp`, `docs/COMPATIBILITY.md`, `smoke_support_matrix_contract` |
| 6 | TimeShift remains diagnostic on Ultra9 instead of being mislabeled as supported | passed | `config/compatibility_profiles.ini`, `docs/COMPATIBILITY.md`, launcher smoke dump |
| 7 | The active local `Heroes IV` lane no longer depends on the deterministic diagnostic remaster filter; it resolves through the OpenVINO contract and records explicit fallback when the model artifact is missing | passed | `config/inference_profiles.ini`, `config/accelerator_backends.ini`, `build/reports/compat/heroes-iv-accelerator.json` |
| 8 | At least 2-3 target games are proven stable on real local binaries | human_needed | Current local lane is intentionally narrowed to `Heroes IV`; it has a real probe pass in `build/reports/compat/heroes-iv.json`, while the other target titles are parked with `enabled=false` until this lane is fully tuned |

## Required Artifacts

| Artifact | Expected | Status | Details |
|----------|----------|--------|---------|
| `config/compatibility_profiles.ini` | Per-game support tiers and wrapper hints | passed | Exists with 4 MVP game entries |
| `src/compatibility/compatibility_catalog.cpp` | Compatibility profile loader | passed | Loads profile keys and formats compatibility labels |
| `src/tools/compatibility_probe.cpp` | Repeatable compatibility CLI | passed | Builds and writes evidence JSON |
| `tests/smoke/compatibility_probe_smoke.cpp` | Probe contract smoke | passed | Green in `ctest -L smoke` |
| `src/launcher/launcher_window.cpp` | Launcher compatibility hints | passed | Applies profile overrides and status text |
| `config/accelerator_backends.ini` | Backend policy for the current Ultra9 lane and later RTX lane | passed | Exists and is consumed by runtime/launcher/probe flows |
| `build/reports/compat/heroes-iv-accelerator.json` | Live compatibility evidence with runtime backend truth | passed | Records `runtime_report_found=true` and `runtime_fallback_reason=model_file_missing` |
| `build/reports/compat/heroes-iv-runtime.json` | Live runtime report for the active game lane | passed | Records `backend_kind=bypass` and the explicit fallback cause |
| `src/tools/support_matrix_cli.cpp` | Support matrix generator | passed | Generates markdown matrix |
| `docs/COMPATIBILITY.md` | Human-readable support matrix | passed | Generated and committed |
| `tests/smoke/support_matrix_contract_smoke.cpp` | Matrix contract smoke | passed | Green in `ctest -L smoke` |

## Key Link Verification

| From | To | Via | Status | Details |
|------|----|-----|--------|---------|
| `src/compatibility/compatibility_catalog.cpp` | `config/compatibility_profiles.ini` | Loader reads support tiers and wrapper hints | passed | Keys `support_tier`, `validation_lane`, `wrapper_hint`, `preferred_pipeline_mode` verified |
| `src/tools/compatibility_probe.cpp` | `src/session/session_orchestrator.cpp` | Probe launches repeatable sessions and records evidence | passed | `Launch`, `session_started`, and `failure_reason` wiring verified |
| `src/session/session_request.cpp` | `src/tools/compatibility_probe.cpp` | Session artifacts preserve compatibility metadata | passed | `compatibility_profile_id`, `support_tier`, `validation_lane`, `wrapper_hint` present |
| `src/launcher/launcher_window.cpp` | `src/compatibility/compatibility_catalog.cpp` | Launcher surfaces support tier, validation lane, and truthful current render lane | passed | `Compatibility:` status text now resolves to `OpenVINO` or explicit fallback |
| `config/inference_profiles.ini` | `src/runtime/ai_pipeline.cpp` | Active `safe` profile resolves to the OpenVINO contract instead of the old stub lane | passed | `accelerator_backend=ultra9-openvino-auto` verified |
| `src/tools/support_matrix_cli.cpp` | `docs/COMPATIBILITY.md` | Generator publishes fallback-aware support matrix | passed | Matrix now includes `validated locally (fallback: model_file_missing)` and only enabled local rows |

## Requirements Coverage

| Requirement | Status | Blocking Issue |
|-------------|--------|----------------|
| `COMP-01` | human_needed | Broader multi-game proof is still pending by design; `Heroes IV` is validated locally, and the other MVP titles are temporarily parked until the current lane is complete |

## Human Verification

Complete the checklist in `.planning/phases/05-game-compatibility/05-USER-SETUP.md`, then verify:

1. `Heroes IV` still produces a report with `session_started=true`.
2. Same-screen compare remains visible and usable on one monitor.
3. Runtime labeling makes it clear that the current lane is an `OpenVINO` contract with explicit fallback, not a hidden diagnostic CPU filter.
4. `docs/COMPATIBILITY.md` now lists only enabled local targets, so the active matrix is focused on `Heroes IV`.
5. `Icewind Dale II`, `Might and Magic VII`, and `TimeShift` are intentionally parked until the current lane is finished.
6. `COMP-01` remains open because the original project requirement is broader than the temporary single-title focus and because the visible-enhancement gap is now blocked by external model deployment, not by compare topology or labeling.

## Result

All automated implementation work and smoke validation passed, and `Heroes IV` still has a real local probe pass on the current machine. Same-screen compare has now been manually validated as working, and the old diagnostic remaster lane has been removed from the active path, but visible improvement is still blocked because the current OpenVINO lane lacks its external ONNX artifact and therefore falls back to `bypass`. Phase 5 should stay open because the broader project requirement still expects more than the temporary single-title focus, and because the remaining gap is now deployment/validation of the real model artifact.
