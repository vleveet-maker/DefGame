---
phase: 4
slug: adaptive-profiles
status: complete
nyquist_compliant: true
wave_0_complete: true
created: 2026-03-17
---

# Phase 4 - Validation Strategy

> Per-phase validation contract for feedback sampling during execution.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest |
| **Config file** | `CMakeLists.txt` |
| **Quick run command** | `ctest --test-dir build --output-on-failure -L smoke -C Debug` |
| **Full suite command** | `ctest --test-dir build --output-on-failure -C Debug` |
| **Estimated runtime** | ~20 seconds |

---

## Sampling Rate

- **After every task commit:** Run `ctest --test-dir build --output-on-failure -L smoke -C Debug`
- **After every plan wave:** Rebuild affected targets and rerun the phase-4 adaptive smoke tests
- **Before `$gsd-verify-work`:** Full smoke suite must be green
- **Max feedback latency:** ~20 seconds for targeted adaptive smoke

---

## Per-Task Verification Map

| Task ID | Plan | Wave | Requirement | Test Type | Automated Command | File Exists? | Status |
|---------|------|------|-------------|-----------|-------------------|-------------|--------|
| 4-01-01 | 01 | 1 | ADAPT-01, ADAPT-02 | build | `cmake --build build --config Debug --target defgame_launcher defgame_benchmark smoke_adaptive_profile_resolver` | W0 | complete |
| 4-01-02 | 01 | 1 | ADAPT-01 | smoke | `ctest --test-dir build --output-on-failure -R smoke_adaptive_profile_resolver -C Debug` | W0 | complete |
| 4-01-03 | 01 | 1 | ADAPT-01, ADAPT-02 | smoke | `ctest --test-dir build --output-on-failure -L smoke -C Debug` | W0 | complete |
| 4-02-01 | 02 | 2 | ADAPT-02 | build+smoke | `cmake --build build --config Debug --target defgame_launcher defgame_benchmark smoke_adaptive_session_policy && ctest --test-dir build --output-on-failure -R smoke_adaptive_session_policy -C Debug` | W0 | complete |
| 4-02-02 | 02 | 2 | ADAPT-01, ADAPT-02 | headless benchmark | `build\\Debug\\defgame_benchmark.exe --source test-window --backend auto --frames 90 --warmup-frames 10 --report-json build\\reports\\phase4-adaptive.json --pipeline ai --provider cpu --profile-tier safe --style-prompt "grim remaster" --inference-config tests\\fixtures\\inference_profiles.ini --execution-lane cpu-functional --game-pace fast --override-mode auto --adaptive-reason manual-check --adaptive-source phase4-validation --allow-runtime-downgrade on --target-min-fps 999 --max-latency-ms 1` | W0 | complete |
| 4-02-03 | 02 | 2 | ADAPT-01, ADAPT-02 | smoke | `ctest --test-dir build --output-on-failure -L smoke -C Debug` | W0 | complete |

---

## Wave 0 Requirements

- [x] `config/adaptive_rules.ini` - central policy table for capability lane + game pace + user bias
- [x] `tests/fixtures/adaptive_rules.ini` - deterministic rules fixture
- [x] `tests/fixtures/adaptive_games.ini` - deterministic game catalog fixture with pacing classes
- [x] `tests/smoke/adaptive_profile_resolver_smoke.cpp` - resolver smoke for CPU/RTX and slow/fast combinations
- [x] `tests/smoke/adaptive_session_policy_smoke.cpp` - launcher/session/runtime smoke for auto-selection and override behavior

---

## Manual-Only Verifications

| Behavior | Requirement | Why Manual | Test Instructions |
|----------|-------------|------------|-------------------|
| Ultra9 chooses truthful CPU-safe or bypass policies instead of pretending RTX/NPU acceleration exists | ADAPT-01, ADAPT-02 | Requires local human review of launcher wording and logs on the current hardware | Launch a slow title and a fast title through `defgame_launcher`, confirm the status/manifest/report show different adaptive decisions and that fast titles can degrade sooner |
| 4080M later upgrades the same rules to stronger TensorRT-capable profiles | ADAPT-01 | Needs the future target machine and local model artifact | Repeat the same sessions on the 4080M machine, confirm the effective provider/profile upgrade without changing the rules format |

---

## Validation Sign-Off

- [x] All tasks have automated verification coverage
- [x] Sampling continuity: no 3 consecutive implementation tasks without automated verify
- [x] Wave 0 bootstrap files exist
- [x] No watch-mode flags
- [x] Feedback latency stays under 20s for smoke paths
- [x] `nyquist_compliant: true` can be set after execution proves the adaptive loop

**Approval:** complete
