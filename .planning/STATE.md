---
gsd_state_version: 1.0
milestone: v1.0
milestone_name: milestone
current_phase: 6
current_phase_name: v1 acceptance
current_plan: Not started
status: planning
stopped_at: Phase 05.1.1 is complete; the next meaningful work is Phase 6 planning plus external model deployment for the Ultra9 OpenVINO lane.
last_updated: "2026-03-18T08:06:09.070Z"
last_activity: 2026-03-18
progress:
  total_phases: 8
  completed_phases: 7
  total_plans: 13
  completed_plans: 13
  percent: 78
---

# Project State

## Project Reference

See: .planning/PROJECT.md (updated 2026-03-16)

**Core value:** Deliver a measurable, low-latency enhancement shell for selected legacy PC games on the user's RTX 4080M hardware.
**Current focus:** Phase 05.1.1 is complete; the next real problem is turning the new Ultra9 OpenVINO contract from truthful fallback into real inference by installing the external model artifact and then deciding how to run Phase 6 acceptance.

## Current Position

**Current Phase:** 6
**Current Phase Name:** v1 acceptance
**Total Phases:** 8
**Current Plan:** Not started
**Total Plans in Phase:** 2
**Status:** Ready to plan
**Last Activity:** 2026-03-18
**Last Activity Description:** Phase 05.1.1 complete, transitioned to Phase 6
**Progress:** 78%
Progress bar: [########--] 78% of currently planned work completed.

## Performance Metrics

**Velocity:**
- Total plans completed: 13
- Average duration: 25 min
- Total execution time: 5.5 hours

**By Phase:**

| Phase | Plans | Total | Avg/Plan |
|-------|-------|-------|----------|
| 1 - Baseline Capture | 2 | 18 min | 9 min |
| 2 - Session Shell | 2 | 25 min | 12.5 min |
| 3 - AI Main Path | 2 | 40 min | 20 min |
| 4 - Adaptive Profiles | 2 | 42 min | 21 min |
| 5 - Game Compatibility | 2 | 43 min | 21.5 min |
| 5.1 - Game Window Capture for Same-Screen Compare | 1 | 35 min | 35 min |
| 5.1.1 - Real Accelerator Backend for Ultra9 and RTX 4080M | 2 | 125 min | 62.5 min |

**Recent Trend:**
- Last 5 plans: 05-01 (24 min), 05-02 (19 min), 05.1-01 (35 min), 05.1.1-01 (55 min), 05.1.1-02 (70 min)
- Trend: Heavier as runtime/accelerator integration gets closer to real hardware

## Pending Todos

- Install the external Ultra9 ONNX artifact expected by `%LOCALAPPDATA%\\DefGame\\models\\ultra9\\heroes-iv-safe.onnx`.
- Re-run `Heroes IV` validation and confirm the runtime stops reporting `runtime_fallback_reason=model_file_missing`.
- Decide whether Phase 6 acceptance should focus first on the current Ultra9 lane or wait for the later `RTX 4080M` TensorRT machine.
- Re-enable the parked titles only after `Heroes IV` has a real accelerator-backed lane worth comparing.

## Decisions Made

| Phase | Summary | Rationale |
|-------|---------|-----------|
| Phase 1 | Keep the D3D11 runtime separate from shell concerns | Preserves the measured baseline runtime as a stable dependency for later phases |
| Phase 2 | Build a separate `defgame_launcher` Win32 executable | Keeps launcher UX, config loading, and orchestration out of the hot runtime loop |
| Phase 2 | Use `config/games.ini` plus `build/session/active-session.json` | Avoids a new parser dependency while still providing editable config and structured handoff |
| Phase 2 | Treat GPU choice as a DefGame device profile, not guaranteed OS routing | Gives an honest UX now and leaves hard adapter forcing to later compatibility work |
| Phase 2 | Own child lifetime with a Job Object and kill-on-close semantics | Makes launch cleanup explicit before AI processing is added |
| Phase 3 | Make runtime mode explicit (`baseline`, `ai`, `bypass`) | Keeps benchmark and launcher/session flows honest about what actually ran |
| Phase 3 | Store model/provider policy in `config/inference_profiles.ini` | Keeps local model artifacts out of source control while making deployment editable |
| Phase 3 | Attempt TensorRT first, then degrade to CPU or bypass | Matches the RTX-first product goal without hard-failing on unsupported machines |
| Phase 4 | Model adaptive quality as `execution lane + game pace + user bias` | Gives the current Ultra9 machine truthful behavior and keeps the later 4080M path reusable |
| Phase 4 | Keep override as bias (`auto`, `prefer-speed`, `prefer-quality`) | Avoids dishonest hardware spoofing in the launcher UX |
| Phase 4 | Allow one bounded warmup downgrade in runtime | Uses existing telemetry without introducing unstable oscillation |
| Phase 05.1 | Fix same-screen compare with target window capture instead of whole-desktop duplication | Removes the self-capture/visibility ambiguity that made one-monitor compare misleading |
| Phase 05.1 | Keep the current Ultra9 processing lane labeled as diagnostic-only until a real accelerator backend exists | Prevents the project from pretending the current CPU filter is already AI inference |
| Phase 05.1.1 | Externalize accelerator policy and add a real OpenVINO-capable backend path with truthful fallback | Replaces the fake diagnostic remaster path with real backend infrastructure while preserving the later TensorRT route |

## Blockers

- The current Ultra9 `Heroes IV` lane now resolves through the OpenVINO contract, but it still falls back to `bypass` because the external model artifact is not installed locally.
- NPU-specific execution is not yet manually validated; current local evidence only proves the OpenVINO contract and explicit fallback path.
- Real target-game capture behavior may still differ across `TimeShift`, `Icewind Dale II`, `Might and Magic VII`, and `Heroes IV`.
- A true local exported one-step model artifact still needs manual validation on the RTX 4080M to prove `provider=tensorrt` outside smoke coverage.
- The current development machine remains `cpu-functional` until a real local model artifact is installed and validated.
- The current external ONNX path assumes an exported image-to-image style tensor contract; raw diffusion repos still need packaging/export work before production use.

## Session

**Last Date:** 2026-03-18 10:55
**Stopped At:** Phase 05.1.1 is complete; next work should plan Phase 6 and install the external Ultra9 model artifact before expecting visible enhancement locally.
**Resume File:** .planning/ROADMAP.md
