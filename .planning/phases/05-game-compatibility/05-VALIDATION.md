---
phase: 5
slug: game-compatibility
status: planned
nyquist_compliant: false
wave_0_complete: false
created: 2026-03-17
---

# Phase 5 - Validation Strategy

> Per-phase validation contract for feedback sampling during execution.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest |
| **Config file** | `CMakeLists.txt` |
| **Quick run command** | `ctest --test-dir build --output-on-failure -L smoke -C Debug` |
| **Full suite command** | `ctest --test-dir build --output-on-failure -C Debug` |
| **Estimated runtime** | ~25 seconds for targeted smoke once probe and matrix fixtures exist |

---

## Sampling Rate

- **After every task commit:** Run `ctest --test-dir build --output-on-failure -L smoke -C Debug`
- **After every plan wave:** Rebuild affected targets and rerun the phase-5 compatibility smoke tests
- **Before `$gsd-verify-work`:** Full smoke suite must be green
- **Max feedback latency:** ~25 seconds for the targeted compatibility smoke path

---

## Per-Task Verification Map

| Task ID | Plan | Wave | Requirement | Test Type | Automated Command | File Exists? | Status |
|---------|------|------|-------------|-----------|-------------------|-------------|--------|
| 5-01-01 | 01 | 1 | COMP-01 | build | `cmake --build build --config Debug --target defgame_launcher defgame_compat_probe` | W0 | pending |
| 5-01-02 | 01 | 1 | COMP-01 | targeted smoke | `ctest --test-dir build --output-on-failure -R smoke_compatibility_probe -C Debug` | W0 | pending |
| 5-01-03 | 01 | 1 | COMP-01 | smoke | `ctest --test-dir build --output-on-failure -L smoke -C Debug` | W0 | pending |
| 5-02-01 | 02 | 2 | COMP-01 | build | `cmake --build build --config Debug --target defgame_launcher defgame_support_matrix smoke_support_matrix_contract` | W0 | pending |
| 5-02-02 | 02 | 2 | COMP-01 | targeted smoke | `ctest --test-dir build --output-on-failure -R smoke_support_matrix_contract -C Debug` | W0 | pending |
| 5-02-03 | 02 | 2 | COMP-01 | smoke | `ctest --test-dir build --output-on-failure -L smoke -C Debug` | W0 | pending |

---

## Wave 0 Requirements

- [ ] `config/compatibility_profiles.ini` - per-game compatibility policy and support tier source of truth
- [ ] `tests/fixtures/compatibility_profiles.ini` - deterministic compatibility fixture
- [ ] `tests/smoke/compatibility_probe_smoke.cpp` - repeatable probe contract smoke
- [ ] `tests/smoke/support_matrix_contract_smoke.cpp` - support-matrix and launcher-hint contract smoke

---

## Manual-Only Verifications

| Behavior | Requirement | Why Manual | Test Instructions |
|----------|-------------|------------|-------------------|
| `Icewind Dale II`, `Might and Magic VII`, and `Heroes IV` complete a stable launch/capture/present session on the current `Ultra9` lane | COMP-01 | Requires real local installs, local wrapper application if needed, and human confirmation that the session is not crashing or black-screening | Install the games, set real `exe_path` and `working_dir`, run `defgame_compat_probe` for each title, and confirm the generated report has `session_started=true`, non-empty `effective_pipeline_mode`, and empty or explanatory `failure_reason` |
| `TimeShift` is recorded honestly as diagnostic or deferred on `Ultra9` instead of being mislabeled as supported | COMP-01 | The current machine is not the final shooter-performance target | Run `defgame_compat_probe --game-id timeshift ...`, confirm the report uses `support_tier=diagnostic-only` or `deferred-rtx`, and that the matrix does not claim current-machine acceptance |
| Future `RTX 4080M` rerun upgrades `TimeShift` from diagnostic to real acceptance if the measured floor holds | COMP-01 | Needs the future target GPU machine | Repeat the same probe or benchmark flow on the `4080M` machine and update the support matrix only if the evidence report shows acceptable stability and FPS |

---

## Validation Sign-Off

- [ ] All phase tasks have automated verification coverage
- [ ] Sampling continuity is preserved through smoke commands
- [ ] Wave 0 bootstrap files exist
- [ ] No watch-mode automation added
- [ ] Feedback latency stays within the smoke budget
- [ ] `nyquist_compliant: true` can be set only after the compatibility smoke path is green and at least the planned manual validations are documented

**Approval:** planned
