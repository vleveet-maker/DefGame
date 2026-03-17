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
- Current local validation lane is intentionally narrowed to `Heroes IV`
- `Icewind Dale II`, `Might and Magic VII`, and `TimeShift` are temporarily parked with `enabled=false` in `D:\DefGame\config\games.ini`
- Re-enable the parked titles only after the `Heroes IV` path is tuned enough to move on

## Local Installs

- [x] **Choose the current active local target**
  - Active title: `Heroes IV`
  - Parked for later: `Icewind Dale II`, `Might and Magic VII`
  - Optional diagnostic title: `TimeShift`

- [x] **Point DefGame at the active real binary**
  - `D:\DefGame\config\games.ini` now contains the real `Heroes IV` binary
  - Keep parked titles disabled until the local `Heroes IV` lane is finished

- [ ] **Keep wrapper fallbacks available**
  - Recommended local tools: `dgVoodoo2`, `cnc-ddraw`
  - Apply a wrapper only when a compatibility hint or probe report indicates present/launch trouble

## Verification

For the current single-game focus, run this command from `D:\DefGame`:

```powershell
D:\DefGame\build\Debug\defgame_compat_probe.exe --game-id heroes-iv --report-json D:\DefGame\build\reports\compat\heroes-iv.json
D:\DefGame\build\Debug\defgame_support_matrix.exe --games-config D:\DefGame\config\games.ini --compat-config D:\DefGame\config\compatibility_profiles.ini --report-dir D:\DefGame\build\reports\compat --output D:\DefGame\docs\COMPATIBILITY.md
```

Expected results:
- `Heroes IV` produces a report with `session_started=true`
- `docs/COMPATIBILITY.md` shows only active titles from `config/games.ini`
- `Heroes IV` remains `validated locally` while the other titles stay parked

Current status:
- `Heroes IV` already returns `session_started=true` and appears as `validated locally`
- `Icewind Dale II`, `Might and Magic VII`, and `TimeShift` are intentionally parked for now

---

**Once the single-game lane is complete:** either move on to the parked titles or explicitly split the broader compatibility requirement into a later phase before marking this file `Complete`.
