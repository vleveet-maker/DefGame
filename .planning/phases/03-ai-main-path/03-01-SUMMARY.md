---
phase: 03-ai-main-path
plan: 01
subsystem: runtime-ai
tags: [onnxruntime, tensorrt, benchmark, d3d11, ctest]
requires:
  - phase: 02-session-shell
    provides: launcher/session flow, runtime metadata handoff, and smoke-tested baseline runtime
provides:
  - explicit baseline/ai/bypass runtime modes
  - external inference profile catalog
  - ONNX Runtime-backed processor foundation plus deterministic stub path
  - benchmark-visible AI telemetry fields
affects: [03-02, 04-adaptive-profiles, 05-game-compatibility]
tech-stack:
  added: [ONNX Runtime GPU Windows package, INI-backed inference profile catalog, AI runtime abstraction]
  patterns: [explicit pipeline modes, config-driven provider policy, benchmark-visible fallback telemetry]
key-files:
  created:
    - config/inference_profiles.ini
    - cmake/onnxruntime.cmake
    - src/config/inference_profile_catalog.h
    - src/config/inference_profile_catalog.cpp
    - src/runtime/ai_pipeline.h
    - src/runtime/ai_pipeline.cpp
  modified:
    - CMakeLists.txt
    - src/app/main.cpp
    - src/runtime/runtime_app.h
    - src/runtime/runtime_app.cpp
    - src/tools/benchmark_cli.cpp
key-decisions:
  - "Make pipeline mode explicit (`baseline`, `ai`, `bypass`) so benchmark and runtime can tell the truth about what happened."
  - "Keep model weights outside the repo and resolve them through one machine-editable `inference_profiles.ini`."
patterns-established:
  - "AI-path observability is part of the runtime contract, not a debug-only extra."
  - "Stub model paths are valid first-class automation targets until a real local model artifact is installed."
requirements-completed: []
duration: 19 min
completed: 2026-03-17
---

# Phase 3 Plan 1: AI Main Path Summary

**Explicit runtime AI modes, external inference profile configuration, and benchmark-visible AI telemetry**

## Performance

- **Duration:** 19 min
- **Completed:** 2026-03-17
- **Tasks:** 3
- **Files modified:** 11

## Accomplishments

- Added `config/inference_profiles.ini` and a dedicated `InferenceProfile` loader so model path, internal resolution, provider preference, and CPU fallback policy all come from one editable source of truth.
- Added `AiPipeline` with explicit `baseline`, `ai`, and `bypass` modes, a deterministic stub processor for automation, and an ONNX Runtime-backed processor path for external models.
- Extended `defgame_app` and `defgame_benchmark` so both accept pipeline/provider/inference-config inputs and emit `pipeline_mode`, `provider`, `model_id`, `fallback_reason`, and `ai_active`.

## Files Created/Modified

- `config/inference_profiles.ini` - Default profile tiers and machine-editable external model contract.
- `cmake/onnxruntime.cmake` - ONNX Runtime package bootstrap and imported target creation.
- `src/config/inference_profile_catalog.h` - Declares the inference-profile contract.
- `src/config/inference_profile_catalog.cpp` - Loads tiered inference profiles from INI.
- `src/runtime/ai_pipeline.h` - Declares the AI pipeline surface and pipeline-state telemetry.
- `src/runtime/ai_pipeline.cpp` - Implements baseline/ai/bypass modes, processor selection, and frame processing.
- `src/app/main.cpp` - Adds runtime CLI flags for pipeline/provider/inference-config.
- `src/runtime/runtime_app.h` - Stores AI pipeline inputs in `RuntimeConfig`.
- `src/runtime/runtime_app.cpp` - Integrates AI processing into the present loop and report JSON.
- `src/tools/benchmark_cli.cpp` - Extends the benchmark CLI with AI-path arguments.
- `CMakeLists.txt` - Wires the new sources into the runtime and benchmark targets.

## Decisions Made

- Used a stub processor path for deterministic smoke coverage instead of blocking Phase 3 on real local weights.
- Preserved one runtime entrypoint instead of creating a separate AI runner, so benchmark and session flows stay aligned.

## Deviations from Plan

- The external ONNX path currently targets exported image-to-image style artifacts that match the runtime tensor contract; raw multi-component diffusion repos still need local packaging/export work outside this repo.

## Issues Encountered

- MSVC required the AI helper types to move out of private nested-class declarations so `unique_ptr` destruction and out-of-line processor implementations compiled cleanly.

## User Setup Required

- To use a real model instead of the stub path, replace the `stub://...` `model_path` values in `config/inference_profiles.ini` with local exported model artifacts that match the runtime contract.

## Next Phase Readiness

- Phase 3 now has a reusable AI-path contract, provider-aware config, and benchmark-visible telemetry.
- Plan `03-02` can finish safe degradation, launcher/runtime config handoff, and dedicated smoke coverage.

---
*Phase: 03-ai-main-path*
*Completed: 2026-03-17*
