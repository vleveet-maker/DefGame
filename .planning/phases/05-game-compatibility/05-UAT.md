---
status: diagnosed
phase: 05-game-compatibility
source: 05-01-SUMMARY.md, 05-02-SUMMARY.md
started: 2026-03-17T19:06:35.1596136+03:00
updated: 2026-03-18T10:55:44+03:00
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
reported: "Сначала обработка делала картинку хуже, а после смягчения теперь они просто не отличаются"
severity: major

### 4. Heroes IV Probe Report Regenerates Cleanly
expected: Running `defgame_compat_probe` for `heroes-iv` should regenerate evidence with `session_started=true`, `runtime_started=true`, and the expected `ai + openvino + safe` intent plus truthful runtime fallback details when the local model artifact is missing.
result: pass

### 5. Active Support Matrix Matches Local Focus
expected: Regenerating `docs/COMPATIBILITY.md` should show only enabled local targets, so the current matrix lists `Heroes IV` with `validated locally` and does not present the parked titles as active.
result: pass

### 6. Same-Screen Compare Topology Works
expected: On one monitor, DefGame should show both halves of the compare view without desktop self-capture ambiguity, so the user can actually compare original vs processed output.
result: pass
reported: "Видно оба"

## Summary

total: 6
passed: 5
issues: 1
pending: 0
skipped: 0

## Implementation Follow-Up

- 2026-03-17: the diagnosed gap was first addressed in code via the fixed `Diagnostic Remaster` CPU lane (`src/runtime/diagnostic_remaster.cpp`) plus truthful runtime and launcher labeling.
- 2026-03-17: an inserted blocker phase (`05.1`) now routes the active `Heroes IV` lane through `capture_source=game-window` with persisted `capture_target_pid` and dedicated smoke coverage, so same-screen compare no longer depends on whole-desktop duplication.
- 2026-03-17: same-screen compare is now manually confirmed as visible and working, but the user explicitly reported that the processed output still behaves like an over-sharpening filter and that the current `Ultra9` lane does not visibly engage NPU or meaningful GPU acceleration.
- 2026-03-17: compare window size was reduced for easier side-by-side use on the current machine; this is a UX fix only and does not change the current processing path.
- 2026-03-17: after softening the diagnostic remaster to remove the worst artifacts, the user reported that the processed output had become effectively indistinguishable from the original. This confirms the current CPU diagnostic path is a dead end, not a tuning problem.
- 2026-03-18: inserted phase `05.1.1` replaced the old `Diagnostic Remaster` lane with a real `OpenVINO` backend contract, plus truthful `bypass` fallback when the external model artifact is not installed locally.
- 2026-03-18: refreshed live `Heroes IV` evidence now records `backend_kind=bypass`, `runtime_fallback_reason=model_file_missing`, and `runtime_report_found=true` instead of leaving the runtime outcome ambiguous.

## Gaps

- truth: "With the current active `Heroes IV` path, the user should see a real AI-style image enhancement rather than a lightweight sharpening/filter pass."
  status: failed
  reason: "User first reported that the processed side looked like a sharpening/filter pass and made the picture worse, and after softening it reported as effectively indistinguishable from the original. Phase `05.1.1` removed that fake enhancement path, but the current machine still lacks the external model artifact, so the runtime now falls back truthfully to `bypass` instead of producing real enhancement."
  severity: major
  test: 3
  root_cause: "The old CPU-only `DiagnosticRemasterProcessor` path has now been removed from the active local lane, but the newly added `OpenVINO` path still depends on an external exported ONNX artifact that is not installed on the current machine. Because of that, the runtime now degrades correctly to `bypass` with `runtime_fallback_reason=model_file_missing`, which is more honest but still does not provide visible AI enhancement yet."
  artifacts:
    - path: "config/inference_profiles.ini"
      issue: "The active local `safe` profile now points to an external OpenVINO/ONNX artifact contract, but the expected file is not installed locally yet"
    - path: "config/accelerator_backends.ini"
      issue: "Backend policy is now correct and truthful, but the configured Ultra9 model artifact path is still unresolved on this machine"
    - path: "src/runtime/ai_pipeline.cpp"
      issue: "The active local AI path now resolves through a real OpenVINO-capable processor chain, but it falls back to `bypass` because the model file is missing"
    - path: "build/reports/compat/heroes-iv-accelerator.json"
      issue: "Current live evidence shows `runtime_fallback_reason=model_file_missing`, so visible enhancement is still blocked by deployment, not by hidden fake processing"
  missing:
    - "Install the exported Ultra9 ONNX artifact expected by the new OpenVINO lane"
    - "Validate that the runtime stops reporting `runtime_fallback_reason=model_file_missing` and starts producing visible enhancement on the current machine"
    - "Only after that, decide whether to keep iterating on Ultra9 or shift the real visual-quality acceptance work to the future 4080M machine"
  debug_session: ""
