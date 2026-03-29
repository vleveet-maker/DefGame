# DefGame Compatibility Matrix

Generated from enabled entries in `config/games.ini` and matching profiles in `config/compatibility_profiles.ini`.

| Game | Support Tier | Validation Lane | Preferred Pipeline | Preferred Profile | Wrapper Hint | Current Status |
|------|--------------|-----------------|--------------------|-------------------|--------------|----------------|
| Heroes IV | functional-candidate | ultra9-functional | ai | safe | dgvoodoo2 | validated locally (real NPU lane, not yet playable) |

## Notes

- `diagnostic-only` means the title can be probed or launched on the current machine, but it is not yet claimed as a fully supported gameplay target.
- `RTX validation pending` means final acceptance is intentionally deferred to the future `4080M` machine.
- Current `Ultra9` `Heroes IV` validation resolves to a fixed-shape `OpenVINO GenAI` image2image pipeline with mixed-device routing `GPU/NPU/GPU`. Live evidence is in `build/reports/compat/heroes-iv-mixed-report.json` and `build/reports/compat/heroes-iv-runtime.json`.
- The lane is truthful but still functional-only on `Ultra9`: the latest live local run measured roughly `0.507 FPS` and `2060 ms` average latency, so this is not yet a playable preset.
- Wrapper hints are guidance, not hard requirements; they should be applied only when local validation shows native launch or present problems.
