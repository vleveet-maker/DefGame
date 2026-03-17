---
phase: 03-ai-main-path
plan: 02
subsystem: fallback-and-validation
tags: [tensorrt, fallback, launcher, smoke, benchmark]
requires:
  - phase: 03-ai-main-path
    provides: explicit runtime AI modes, inference profile config, and benchmark AI telemetry
provides:
  - tensorrt-to-cpu-to-bypass degradation logic
  - launcher-to-runtime inference config handoff
  - phase-3 smoke tests for runtime modes and benchmark JSON
  - GPU-capable ONNX Runtime packaging with provider DLL deployment
affects: [04-adaptive-profiles, 05-game-compatibility, 06-v1-acceptance]
tech-stack:
  added: [ONNX Runtime GPU Windows package, TensorRT provider attempt, phase-3 CTest smoke fixtures]
  patterns: [truthful degradation logging, deterministic fixture profiles, launcher/runtime config parity]
key-files:
  created:
    - tests/fixtures/inference_profiles.ini
    - tests/smoke/runtime_ai_modes_smoke.cpp
    - tests/smoke/benchmark_ai_contract_smoke.cpp
  modified:
    - CMakeLists.txt
    - cmake/onnxruntime.cmake
    - src/runtime/ai_pipeline.cpp
    - src/session/session_orchestrator.cpp
key-decisions:
  - "Attempt TensorRT for external models, but always preserve a truthful fallback reason when CPU or bypass wins."
  - "Keep launcher-driven sessions on the same inference-config contract as direct runtime and benchmark runs."
patterns-established:
  - "Provider startup behavior is testable through headless smoke cases, not just local manual GPU runs."
  - "Benchmark JSON is the comparison surface for baseline, AI, and bypass."
requirements-completed: [PIPE-02, PIPE-03]
duration: 21 min
completed: 2026-03-17
---

# Phase 3 Plan 2: Fallback and Validation Summary

**TensorRT-aware degradation, launcher/runtime inference-config handoff, and dedicated Phase 3 smoke coverage**

## Performance

- **Duration:** 21 min
- **Completed:** 2026-03-17
- **Tasks:** 3
- **Files modified:** 7

## Accomplishments

- Switched ONNX Runtime packaging to the GPU Windows artifact, copied the shared provider DLLs, and made the runtime attempt TensorRT for external models before degrading to CPU or bypass.
- Fixed launcher-to-runtime `--inference-config` path resolution so local development sessions find the project-level `config/inference_profiles.ini` instead of a non-existent build-local config path.
- Added dedicated Phase 3 smoke coverage for runtime AI modes and benchmark JSON contracts, including CPU AI, TensorRT fallback, missing model, and forced bypass cases.

## Files Created/Modified

- `cmake/onnxruntime.cmake` - Uses the GPU Windows ONNX Runtime package and exposes provider DLL paths.
- `CMakeLists.txt` - Copies TensorRT/CUDA/shared provider DLLs and registers phase-3 smoke targets.
- `src/runtime/ai_pipeline.cpp` - Attempts TensorRT for external models and degrades safely when startup fails.
- `src/session/session_orchestrator.cpp` - Resolves the runtime-facing inference config path correctly for local builds.
- `tests/fixtures/inference_profiles.ini` - Supplies deterministic stub, missing-model, and TensorRT-fallback profiles.
- `tests/smoke/runtime_ai_modes_smoke.cpp` - Verifies runtime mode/provider/fallback behavior.
- `tests/smoke/benchmark_ai_contract_smoke.cpp` - Verifies the expanded benchmark JSON contract.

## Decisions Made

- Kept TensorRT startup opportunistic and machine-dependent, but made the failure path first-class instead of pretending unsupported environments do not exist.
- Reused the existing smoke style of spawning real binaries so Phase 3 stays close to how the product actually runs.

## Deviations from Plan

- Manual acceptance on a real RTX 4080M with installed local TensorRT dependencies is still required to prove `provider=tensorrt` on the user's exact machine. Automated coverage proves the degradation path and JSON contract, not the local GPU driver stack.

## Issues Encountered

- The launcher originally pointed `--inference-config` at `build\\config\\inference_profiles.ini`; path resolution had to be corrected so local sessions pick up the project-root config.

## User Setup Required

- Install a real local ONNX/TensorRT-compatible model artifact and, if needed, the local TensorRT/CUDA runtime dependencies required by that artifact before expecting `provider=tensorrt` on manual runs.

## Next Phase Readiness

- Phase 3 requirements are now satisfied in code and smoke coverage.
- Phase 4 can build adaptive profile selection on top of a stable AI-path contract, explicit provider outcomes, and benchmark-visible fallback data.

---
*Phase: 03-ai-main-path*
*Completed: 2026-03-17*
