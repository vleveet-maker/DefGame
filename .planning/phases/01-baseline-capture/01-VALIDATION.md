---
phase: 1
slug: baseline-capture
status: draft
nyquist_compliant: false
wave_0_complete: false
created: 2026-03-16
---

# Phase 1 - Validation Strategy

> Per-phase validation contract for feedback sampling during execution.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest |
| **Config file** | `CMakeLists.txt` |
| **Quick run command** | `ctest --test-dir build --output-on-failure -L smoke` |
| **Full suite command** | `ctest --test-dir build --output-on-failure` |
| **Estimated runtime** | ~20 seconds |

---

## Sampling Rate

- **After every task commit:** Run `ctest --test-dir build --output-on-failure -L smoke`
- **After every plan wave:** Run `ctest --test-dir build --output-on-failure`
- **Before `$gsd-verify-work`:** Full suite must be green
- **Max feedback latency:** 20 seconds for smoke commands

---

## Per-Task Verification Map

| Task ID | Plan | Wave | Requirement | Test Type | Automated Command | File Exists? | Status |
|---------|------|------|-------------|-----------|-------------------|-------------|--------|
| 1-01-01 | 01 | 1 | PIPE-01 | build+smoke | `cmake -S . -B build && cmake --build build --config Debug --target defgame_app smoke_runtime_boot && ctest --test-dir build --output-on-failure -R smoke_runtime_boot` | W0 | pending |
| 1-01-02 | 01 | 1 | PIPE-01 | smoke | `ctest --test-dir build --output-on-failure -R smoke_runtime_boot` | W0 | pending |
| 1-01-03 | 01 | 1 | PIPE-01 | smoke | `ctest --test-dir build --output-on-failure -R smoke_runtime_boot` | W0 | pending |
| 1-02-01 | 02 | 2 | ADAPT-03 | smoke | `cmake --build build --config Debug --target smoke_metrics_pipeline && ctest --test-dir build --output-on-failure -R smoke_metrics_pipeline` | W0 | pending |
| 1-02-02 | 02 | 2 | ADAPT-03 | cli smoke | `build\\Debug\\defgame_benchmark.exe --source test-window --backend auto --frames 120 --report-json build\\reports\\phase1-metrics.json` | W0 | pending |
| 1-02-03 | 02 | 2 | ADAPT-03 | smoke | `ctest --test-dir build --output-on-failure -L smoke` | W0 | pending |

---

## Wave 0 Requirements

- [ ] `CMakeLists.txt` - adds `include(CTest)` and `enable_testing()`
- [ ] `tests/smoke/runtime_boot_smoke.cpp` - startup and backend-selection smoke check for PIPE-01
- [ ] `tests/smoke/metrics_pipeline_smoke.cpp` - metrics JSON contract smoke check for ADAPT-03

---

## Manual-Only Verifications

All phase-1 behaviors should have automated verification. Manual spot-checks are optional only for viewing the preview window and confirming that the window title shows live metrics.

---

## Validation Sign-Off

- [ ] All tasks have `<automated>` verify commands
- [ ] Sampling continuity: no 3 consecutive implementation tasks without automated verify
- [ ] Wave 0 bootstrap files exist
- [ ] No watch-mode flags
- [ ] Feedback latency stays under 20s for smoke paths
- [ ] `nyquist_compliant: true` can be set after execution proves the loop

**Approval:** pending
