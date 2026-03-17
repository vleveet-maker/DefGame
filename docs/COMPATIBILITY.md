# DefGame Compatibility Matrix

Generated from `config/games.ini` and `config/compatibility_profiles.ini`.

| Game | Support Tier | Validation Lane | Preferred Pipeline | Preferred Profile | Wrapper Hint | Current Status |
|------|--------------|-----------------|--------------------|-------------------|--------------|----------------|
| TimeShift | diagnostic-only | rtx-acceptance | bypass | safe | none | RTX validation pending |
| Icewind Dale II | functional-candidate | ultra9-functional | ai | safe | cnc-ddraw | manual validation pending |
| Might and Magic VII | functional-candidate | ultra9-functional | ai | safe | dgvoodoo2 | manual validation pending |
| Heroes IV | functional-candidate | ultra9-functional | ai | safe | dgvoodoo2 | manual validation pending |

## Notes

- `diagnostic-only` means the title can be probed or launched on the current machine, but it is not yet claimed as a fully supported gameplay target.
- `RTX validation pending` means final acceptance is intentionally deferred to the future `4080M` machine.
- Wrapper hints are guidance, not hard requirements; they should be applied only when local validation shows native launch or present problems.
