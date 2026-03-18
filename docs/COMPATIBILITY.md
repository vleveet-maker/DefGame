# DefGame Compatibility Matrix

Generated from enabled entries in `config/games.ini` and matching profiles in `config/compatibility_profiles.ini`.

| Game | Support Tier | Validation Lane | Preferred Pipeline | Preferred Profile | Wrapper Hint | Current Status |
|------|--------------|-----------------|--------------------|-------------------|--------------|----------------|
| Heroes IV | functional-candidate | ultra9-functional | ai | safe | dgvoodoo2 | validated locally (fallback: model_file_missing) |

## Notes

- `diagnostic-only` means the title can be probed or launched on the current machine, but it is not yet claimed as a fully supported gameplay target.
- `RTX validation pending` means final acceptance is intentionally deferred to the future `4080M` machine.
- Current `Ultra9` `Heroes IV` validation resolves to the `NPU`-first `OpenVINO` backend contract; if the local exported model artifact is missing or the device path is unavailable, the runtime falls back explicitly instead of pretending the old diagnostic filter is AI enhancement.
- Wrapper hints are guidance, not hard requirements; they should be applied only when local validation shows native launch or present problems.
