---
status: diagnosed
phase: 05-game-compatibility
source: 05-01-SUMMARY.md, 05-02-SUMMARY.md
started: 2026-03-17T19:06:35.1596136+03:00
updated: 2026-03-17T19:19:26.4382104+03:00
---

## Current Test
<!-- OVERWRITE each test - shows where we are -->

[testing complete]

## Tests

### 1. Launcher Shows Only Heroes IV
expected: Opening DefGame should show exactly one active local game: `Heroes IV`. The launcher should allow free-text style input, show compatibility guidance for the game, and keep the Start action enabled.
result: pass

### 2. Start Heroes IV Session
expected: Starting the active game from the launcher should launch `Heroes IV` and the runtime together without an immediate launch error. The session should remain in the `heroes-iv` compatibility lane rather than falling back to an unrelated title.
result: pass

### 3. Heroes IV Shows Perceptible AI Enhancement
expected: With the current active `Heroes IV` path, the user should be able to notice at least some visible difference between the original frame and the AI-processed frame instead of seeing an effectively unchanged image.
result: issue
reported: "Всё работает улучшений графики не видно"
severity: major

### 4. Heroes IV Probe Report Regenerates Cleanly
expected: Running `defgame_compat_probe` for `heroes-iv` should regenerate evidence with `session_started=true`, `runtime_started=true`, and the expected `ai` + `cpu` + `safe` local path.
result: pass

### 5. Active Support Matrix Matches Local Focus
expected: Regenerating `docs/COMPATIBILITY.md` should show only enabled local targets, so the current matrix lists `Heroes IV` with `validated locally` and does not present the parked titles as active.
result: pass

## Summary

total: 5
passed: 4
issues: 1
pending: 0
skipped: 0

## Gaps

- truth: "With the current active `Heroes IV` path, the user should be able to notice at least some visible difference between the original frame and the AI-processed frame instead of seeing an effectively unchanged image."
  status: failed
  reason: "User reported: Всё работает улучшений графики не видно"
  severity: major
  test: 3
  root_cause: "The current local `safe` inference profile still points at `stub://safe-remaster`, so `AiPipeline` initializes `StubImageProcessor` instead of a real ONNX image-to-image model. That stub only applies a mild prompt-seeded contrast and color lift, which keeps the compatibility path alive but does not create a clearly perceptible remaster effect in Heroes IV."
  artifacts:
    - path: "config/inference_profiles.ini"
      issue: "All active local profiles still use `stub://...` model paths instead of real exported weights"
    - path: "src/runtime/ai_pipeline.cpp"
      issue: "`StubImageProcessor` performs only lightweight contrast/lift/warmth adjustments, not real diffusion inference"
  missing:
    - "Replace the active local `safe` profile with a real ONNX image-to-image model path that can run on the current Ultra9 validation lane"
    - "Or add an explicit stronger diagnostic enhancement mode so users can visibly distinguish AI output from baseline before RTX migration"
  debug_session: ""
