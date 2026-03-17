---
phase: 2
slug: session-shell
status: complete
nyquist_compliant: true
wave_0_complete: true
created: 2026-03-17
---

# Phase 2 - Validation Strategy

> Per-phase validation contract for feedback sampling during execution.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest |
| **Config file** | `CMakeLists.txt` |
| **Quick run command** | `ctest --test-dir build --output-on-failure -L smoke -C Debug` |
| **Full suite command** | `ctest --test-dir build --output-on-failure -C Debug` |
| **Estimated runtime** | ~25 seconds |

---

## Sampling Rate

- **After every task commit:** Run `ctest --test-dir build --output-on-failure -L smoke -C Debug`
- **After every plan wave:** Run `ctest --test-dir build --output-on-failure -C Debug`
- **Before `$gsd-verify-work`:** Full suite must be green
- **Max feedback latency:** 25 seconds for smoke commands

---

## Per-Task Verification Map

| Task ID | Plan | Wave | Requirement | Test Type | Automated Command | File Exists? | Status |
|---------|------|------|-------------|-----------|-------------------|-------------|--------|
| 2-01-01 | 01 | 1 | SESS-01, SESS-02 | build+smoke | `cmake --build build --config Debug --target defgame_launcher smoke_session_shell_boot && ctest --test-dir build --output-on-failure -R smoke_session_shell_boot -C Debug` | W0 | passed |
| 2-01-02 | 01 | 1 | SESS-01, SESS-02, SESS-03 | smoke | `ctest --test-dir build --output-on-failure -R smoke_session_shell_boot -C Debug` | W0 | passed |
| 2-01-03 | 01 | 1 | SESS-01, SESS-02, SESS-03 | smoke | `ctest --test-dir build --output-on-failure -R smoke_session_shell_boot -C Debug` | W0 | passed |
| 2-02-01 | 02 | 2 | SESS-01, SESS-03 | build+smoke | `cmake --build build --config Debug --target defgame_launcher fake_game_fixture smoke_session_launch && ctest --test-dir build --output-on-failure -R smoke_session_launch -C Debug` | W0 | passed |
| 2-02-02 | 02 | 2 | SESS-01, SESS-02, SESS-03 | headless cli smoke | `build\\Debug\\defgame_launcher.exe --catalog-file build\\tests\\session-catalog.ini --auto-start fake-game --adapter-index 0 --style-prompt "grim remaster" --session-report build\\reports\\phase2-session.json` | W0 | passed |
| 2-02-03 | 02 | 2 | SESS-01, SESS-02, SESS-03 | smoke | `ctest --test-dir build --output-on-failure -L smoke -C Debug` | W0 | passed |

---

## Wave 0 Requirements

- [x] `tests/smoke/session_shell_boot_smoke.cpp` - launcher boot smoke for catalog/device-profile/prompt contract
- [x] `tests/smoke/session_launch_smoke.cpp` - session launch smoke for manifest/report contract
- [x] `tests/fixtures/fake_game.cpp` - deterministic child-process fixture for launcher/session tests

---

## Manual-Only Verifications

| Behavior | Requirement | Why Manual | Test Instructions |
|----------|-------------|------------|-------------------|
| Launcher layout feels readable and the free-form prompt is obvious before Start | SESS-03 | CTest can verify controls and state dumps, but not human readability | Run `build\\Debug\\defgame_launcher.exe`, confirm game combo, device-profile combo, prompt field, and Start button are visible in the first window |

---

## Validation Sign-Off

- [x] All tasks have `<automated>` verify commands
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] Wave 0 bootstrap files exist
- [x] No watch-mode flags
- [x] Feedback latency stays under 25s for smoke paths
- [x] `nyquist_compliant: true` can be set after execution proves the shell loop

**Approval:** approved locally on 2026-03-17
