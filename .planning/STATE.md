# Project State

## Project Reference

See: .planning/PROJECT.md (updated 2026-03-16)

**Core value:** Deliver a measurable, low-latency enhancement shell for selected legacy PC games on the user's RTX 4080M hardware.
**Current focus:** Phase 5 implementation is complete; next step is real target-game validation on the current Ultra9 machine before COMP-01 can be closed honestly

## Current Position

**Current Phase:** 5
**Current Phase Name:** Game Compatibility
**Total Phases:** 6
**Current Plan:** 2
**Total Plans in Phase:** 2
**Status:** Awaiting human verification
**Last Activity:** 2026-03-17
**Last Activity Description:** Executed both Phase 5 plans: compatibility profiles, compatibility probe, launcher hints, support matrix generation, and phase-level verification now exist, but real game installs are still needed before marking COMP-01 complete.
**Progress:** 67%
Progress bar: [#######---] 67% of currently planned work completed.

## Performance Metrics

**Velocity:**
- Total plans completed: 8
- Average duration: 15 min
- Total execution time: 2.0 hours

**By Phase:**

| Phase | Plans | Total | Avg/Plan |
|-------|-------|-------|----------|
| 1 - Baseline Capture | 2 | 18 min | 9 min |
| 2 - Session Shell | 2 | 25 min | 12.5 min |
| 3 - AI Main Path | 2 | 40 min | 20 min |
| 4 - Adaptive Profiles | 2 | 42 min | 21 min |

**Recent Trend:**
- Last 5 plans: 02-02 (22 min), 03-01 (19 min), 03-02 (21 min), 04-01 (18 min), 04-02 (24 min)
- Trend: Slightly heavier but stable

## Pending Todos

- Install the real local binaries for `Icewind Dale II`, `Might and Magic VII`, and `Heroes IV`, then set `exe_path` and `working_dir` in `config/games.ini`.
- Run `defgame_compat_probe` for the three slow titles and regenerate `docs/COMPATIBILITY.md` with `--report-dir`.
- Keep `TimeShift` in the current `diagnostic-only` lane until it is revalidated on the future `RTX 4080M` machine.

## Decisions Made

| Phase | Summary | Rationale |
|-------|---------|-----------|
| Phase 1 | Keep the D3D11 runtime separate from shell concerns | Preserves the measured baseline runtime as a stable dependency for later phases |
| Phase 2 | Build a separate `defgame_launcher` Win32 executable | Keeps launcher UX, config loading, and orchestration out of the hot runtime loop |
| Phase 2 | Use `config/games.ini` plus `build/session/active-session.json` | Avoids a new parser dependency while still providing editable config and structured handoff |
| Phase 2 | Treat GPU choice as a DefGame device profile, not guaranteed OS routing | Gives an honest UX now and leaves hard adapter forcing to later compatibility work |
| Phase 2 | Own child lifetime with a Job Object and kill-on-close semantics | Makes launch cleanup explicit before AI processing is added |
| Phase 3 | Make runtime mode explicit (`baseline`, `ai`, `bypass`) | Keeps benchmark and launcher/session flows honest about what actually ran |
| Phase 3 | Store model/provider policy in `config/inference_profiles.ini` | Keeps local model artifacts out of source control while making deployment editable |
| Phase 3 | Attempt TensorRT first, then degrade to CPU or bypass | Matches the RTX-first product goal without hard-failing on unsupported machines |
| Phase 4 | Model adaptive quality as `execution lane + game pace + user bias` | Gives the current Ultra9 machine truthful behavior and keeps the later 4080M path reusable |
| Phase 4 | Keep override as bias (`auto`, `prefer-speed`, `prefer-quality`) | Avoids dishonest hardware spoofing in the launcher UX |
| Phase 4 | Allow one bounded warmup downgrade in runtime | Uses existing telemetry without introducing unstable oscillation |

## Blockers

- Real target-game capture behavior may still differ across `TimeShift`, `Icewind Dale II`, `Might and Magic VII`, and `Heroes IV`.
- A true local exported one-step model artifact still needs manual validation on the RTX 4080M to prove `provider=tensorrt` outside smoke coverage.
- The current development machine remains `cpu-functional`; no NPU backend exists yet, by design.
- The current external ONNX path assumes an exported image-to-image style tensor contract; raw diffusion repos still need packaging/export work before production use.

## Session

**Last Date:** 2026-03-17 11:55
**Stopped At:** Executed Phase 5 automation; waiting for manual target-game validation before phase completion.
**Resume File:** .planning/ROADMAP.md
