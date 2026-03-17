---
phase: 3
slug: ai-main-path
status: complete
nyquist_compliant: true
wave_0_complete: true
created: 2026-03-17
---

# Phase 3 - Validation Strategy

> Per-phase validation contract for feedback sampling during execution.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest |
| **Config file** | `CMakeLists.txt` |
| **Quick run command** | `ctest --test-dir build --output-on-failure -L smoke -C Debug` |
| **Full suite command** | `ctest --test-dir build --output-on-failure -C Debug` |
| **Estimated runtime** | ~15 seconds |

---

## Sampling Rate

- **After every task commit or logical checkpoint:** Run `ctest --test-dir build --output-on-failure -L smoke -C Debug`
- **After every plan wave:** Rebuild affected targets and rerun the targeted phase-3 smoke tests
- **Before `$gsd-verify-work`:** Full smoke suite must be green
- **Max feedback latency:** ~15 seconds for the smoke path on the current workstation

---

## Per-Task Verification Map

| Task ID | Plan | Wave | Requirement | Test Type | Automated Command | File Exists? | Status |
|---------|------|------|-------------|-----------|-------------------|-------------|--------|
| 3-01-01 | 01 | 1 | PIPE-02 | build | `cmake -S . -B build && cmake --build build --config Debug --target defgame_app defgame_benchmark` | W0 | passed |
| 3-01-02 | 01 | 1 | PIPE-02 | targeted smoke | `ctest --test-dir build --output-on-failure -R smoke_runtime_ai_modes -C Debug` | W0 | passed |
| 3-01-03 | 01 | 1 | PIPE-02 | benchmark contract | `ctest --test-dir build --output-on-failure -R smoke_benchmark_ai_contract -C Debug` | W0 | passed |
| 3-02-01 | 02 | 2 | PIPE-03 | build+smoke | `cmake --build build --config Debug --target smoke_runtime_ai_modes smoke_benchmark_ai_contract && ctest --test-dir build --output-on-failure -L smoke -C Debug` | W0 | passed |
| 3-02-02 | 02 | 2 | PIPE-03 | headless benchmark | `build\\Debug\\defgame_benchmark.exe --source test-window --backend auto --frames 60 --warmup-frames 5 --report-json build\\reports\\phase3-ai.json --pipeline ai --provider cpu --profile-tier safe --style-prompt "grim remaster" --inference-config tests\\fixtures\\inference_profiles.ini` | W0 | passed via smoke wrapper |
| 3-02-03 | 02 | 2 | PIPE-02, PIPE-03 | full smoke | `ctest --test-dir build --output-on-failure -L smoke -C Debug` | W0 | passed |

---

## Wave 0 Requirements

- [x] `config/inference_profiles.ini` - editable inference-profile source of truth
- [x] `tests/fixtures/inference_profiles.ini` - deterministic test profiles including stub, missing-model, and TensorRT-fallback cases
- [x] `tests/smoke/runtime_ai_modes_smoke.cpp` - runtime mode/provider/fallback smoke
- [x] `tests/smoke/benchmark_ai_contract_smoke.cpp` - benchmark JSON contract smoke

---

## Manual-Only Verifications

| Behavior | Requirement | Why Manual | Test Instructions |
|----------|-------------|------------|-------------------|
| Real RTX path activates TensorRT on the user's 4080M with an installed local model artifact | PIPE-02, PIPE-03 | Automated smoke uses stub profiles and cannot guarantee local TensorRT/CUDA runtime presence | Install a local external ONNX/TensorRT artifact, run `build\\Debug\\defgame_benchmark.exe --source test-window --backend auto --frames 120 --warmup-frames 10 --report-json build\\reports\\phase3-rtx.json --pipeline ai --provider tensorrt --profile-tier high --style-prompt "grim remaster" --inference-config config\\inference_profiles.ini`, confirm `provider` is `tensorrt` or a clear fallback reason is emitted |
| CPU-functional path works on the Ultra9 machine without demanding playable FPS | PIPE-03 | CPU performance depends on the local model artifact and machine setup | Run the same command with `--provider cpu --profile-tier safe`, confirm successful run or explicit `bypass` with non-empty `fallback_reason` |

---

## Validation Sign-Off

- [x] All phase tasks have automated verification coverage
- [x] Sampling continuity stays intact through targeted smoke commands
- [x] Wave 0 bootstrap files exist
- [x] No watch-mode or manual-only automation dependencies were added
- [x] Feedback latency remains within the smoke budget
- [x] `nyquist_compliant: true` is justified by green smoke coverage across baseline, AI, bypass, and benchmark contracts

**Approval:** approved locally on 2026-03-17
