# Phase 5: User Setup Required

**Generated:** 2026-03-17
**Phase:** 05-game-compatibility
**Status:** Incomplete

Complete these items before `COMP-01` can be marked as truly verified on the current machine.

## Current Progress

- `Heroes IV` is installed and wired in `D:\DefGame\config\games.ini`
- Local probe passed on `2026-03-17`
- Evidence files:
  - `D:\DefGame\build\reports\compat\heroes-iv.json`
  - `D:\DefGame\build\reports\compat\heroes-iv-session.json`
- Remaining MVP titles still needed for honest closure: `Icewind Dale II`, `Might and Magic VII`

## Local Installs

- [ ] **Install the slow-target games on the current Ultra9 machine**
  - Required titles: `Icewind Dale II`, `Might and Magic VII`, `Heroes IV`
  - Optional diagnostic title: `TimeShift`

- [ ] **Point DefGame at the real binaries**
  - Edit `D:\DefGame\config\games.ini`
  - Fill `exe_path=` and `working_dir=` for each installed title

- [ ] **Keep wrapper fallbacks available**
  - Recommended local tools: `dgVoodoo2`, `cnc-ddraw`
  - Apply a wrapper only when a compatibility hint or probe report indicates present/launch trouble

## Verification

After the games are installed, run these commands from `D:\DefGame`:

```powershell
D:\DefGame\build\Debug\defgame_compat_probe.exe --game-id icewind-dale-ii --report-json D:\DefGame\build\reports\compat\icewind-dale-ii.json
D:\DefGame\build\Debug\defgame_compat_probe.exe --game-id might-and-magic-vii --report-json D:\DefGame\build\reports\compat\might-and-magic-vii.json
D:\DefGame\build\Debug\defgame_compat_probe.exe --game-id heroes-iv --report-json D:\DefGame\build\reports\compat\heroes-iv.json
D:\DefGame\build\Debug\defgame_compat_probe.exe --game-id timeshift --report-json D:\DefGame\build\reports\compat\timeshift.json
D:\DefGame\build\Debug\defgame_support_matrix.exe --games-config D:\DefGame\config\games.ini --compat-config D:\DefGame\config\compatibility_profiles.ini --report-dir D:\DefGame\build\reports\compat --output D:\DefGame\docs\COMPATIBILITY.md
```

Expected results:
- The three slow titles produce reports with `session_started=true`
- `docs/COMPATIBILITY.md` can move slow titles from `manual validation pending` to `validated locally`
- `TimeShift` stays `diagnostic-only` / `RTX validation pending` until the future 4080M validation

Current status:
- `Heroes IV` already returns `session_started=true` and appears as `validated locally`
- `Icewind Dale II` and `Might and Magic VII` are still pending local install and probe

---

**Once all items complete:** Mark status as `Complete` at the top of this file.
