# Phase 5: Game Compatibility - Research

**Researched:** 2026-03-17
**Domain:** Repeatable legacy-game compatibility policy, evidence capture, and per-title quirks
**Confidence:** MEDIUM

## Summary

Phase 5 should turn DefGame from a generic shell into a compatibility-driven launcher for the exact MVP game list: `TimeShift`, `Icewind Dale II`, `Might and Magic VII`, and `Heroes IV`. The phase goal is not universal retro-game support. It is a repeatable support contract: each target title gets an explicit compatibility profile, an evidence report, and a documented status that tells the truth about the current machine.

That truth matters because the current development box is `Ultra9` without the final `RTX 4080M`. On this machine, the strongest near-term acceptance path is the slower trio: `Icewind Dale II`, `Might and Magic VII`, and `Heroes IV`. `TimeShift` is still important, but on the current hardware it should be treated as a launch/capture diagnostic lane, not as a performance success target. Phase 6 on the `4080M` can then promote it from diagnostic to acceptance if the measured floor is good enough.

**Primary recommendation:** build Phase 5 around a separate compatibility profile catalog plus a repeatable evidence pipeline. Store per-game quirks, wrapper hints, and honest support tiers in data. Add a CLI probe that can produce machine-readable compatibility reports. Then generate a support matrix and launcher hints from those same artifacts so support is never "magic launch folklore."

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|-----------------|
| COMP-01 | DefGame can run stable launch/capture/present sessions for at least 2-3 target games from the initial list | A compatibility profile catalog, bounded probe flow, and support-matrix evidence can make 2-3 slow titles repeatable on the current machine while keeping `TimeShift` honest as a deferred RTX lane |
</phase_requirements>

## Current Constraints

- The current machine is `Ultra9` without the target `RTX 4080M`, so this phase must prioritize truthful functional compatibility over shooter-grade performance.
- Existing Phase 4 logic already classifies `TimeShift` as `fast` and the other three target titles as `slow`; compatibility work should reuse that pacing split rather than rediscover it.
- The current runtime stack already has measurable session artifacts: `active-session.json`, launcher session reports, and benchmark JSON. Phase 5 should extend those, not invent a second reporting story.
- Real target-game validation requires local installs and real `exe_path` / `working_dir` values. The repo must not fake that those binaries exist.

## Target Game Triage

| Game | Pace | Graphics/API era signal | Current-machine target | Compatibility posture |
|------|------|-------------------------|------------------------|-----------------------|
| `Icewind Dale II` | `slow` | Legacy DirectX 6 era title with community black-screen/display complaints on modern Windows | Functional support candidate on `Ultra9` | Prioritize stable launch/capture/present, safe CPU or baseline path, wrapper hint if native present is unstable |
| `Might and Magic VII` | `slow` | Late-1990s DirectX-era PC RPG with legacy renderer expectations | Functional support candidate on `Ultra9` | Prioritize stable launch/capture/present and documented renderer/wrapper fallback |
| `Heroes IV` | `slow` | Early-2000s DirectX 8 era title | Functional support candidate on `Ultra9` | Prioritize repeatable launcher/runtime profile with wrapper hint if needed |
| `TimeShift` | `fast` | DX9 / shooter-era title with much higher frame-pressure | Diagnostic-only on `Ultra9`, real acceptance deferred to `4080M` | Prove launch/capture/report behavior now, keep performance claims deferred |

**Inference from sources:** the wrapper mapping below is based on the graphics era of each title plus community compatibility reports, not on hard in-repo validation yet. Treat wrapper hints as candidate defaults until local evidence confirms them.

## Recommended Compatibility Data Model

| Surface | Proposed additions | Why |
|---------|--------------------|-----|
| `config/compatibility_profiles.ini` | `support_tier`, `validation_lane`, `preferred_pipeline_mode`, `preferred_provider`, `preferred_profile_tier`, `preferred_backend`, `capture_source_override`, `wrapper_hint`, `notes_slug`, `minimum_probe_seconds` | Keeps game-specific support logic editable and separate from the base game catalog |
| `SessionLaunchRequest` + session JSON | `compatibility_profile_id`, `support_tier`, `validation_lane`, `wrapper_hint`, `notes_slug`, `compatibility_evidence_path` | Makes every launched session auditable |
| Compatibility probe report | `game_id`, `support_tier`, `validation_lane`, `session_started`, `runtime_started`, `effective_pipeline_mode`, `effective_provider`, `effective_profile_tier`, `wrapper_hint`, `failure_reason` | Creates repeatable evidence instead of anecdotal support claims |
| `docs/COMPATIBILITY.md` | Generated or semi-generated matrix for all target titles | Converts raw reports into a human-readable support contract |

## Architecture Patterns

### Pattern 1: Separate Compatibility from Adaptive Policy

**What:** keep game-compatibility quirks in a dedicated `compatibility_profiles.ini` and loader, instead of overloading `games.ini` or `adaptive_rules.ini`.
**Why:** Phase 4 answers "what quality should we try?" while Phase 5 answers "what is honestly supported for this title on this lane?"

### Pattern 2: Evidence Beats Memory

**What:** add a small compatibility probe CLI that produces machine-readable reports for a chosen game/config.
**Why:** support is repeatable only if it can be regenerated from config + probe, not from remembered manual steps.

### Pattern 3: Honest Support Tiers

**What:** use explicit tiers such as `functional-candidate`, `supported-functional`, `diagnostic-only`, and `deferred-rtx`.
**Why:** on the current machine, `TimeShift` should not be mislabeled as "supported" if only launch/capture works.

### Pattern 4: Wrapper Hints Are Data

**What:** store `wrapper_hint` and a short `notes_slug` in compatibility profiles and surface them in launcher/docs.
**Why:** legacy compatibility often depends on a known wrapper path; storing that in data prevents "tribal knowledge" drift.

### Anti-Patterns to Avoid

- Claiming `TimeShift` is accepted on `Ultra9` without a shooter-grade FPS floor.
- Encoding per-game quirks directly in launcher UI strings.
- Burying wrapper recommendations in free-form docs without machine-readable config.
- Requiring users to rediscover launch flags or backend choices every time they test a game.

## Suggested Support Tiers

| Tier | Meaning |
|------|---------|
| `functional-candidate` | Expected to complete launch/capture/present on the current machine, but still needs local evidence |
| `supported-functional` | Has a repeatable working preset plus at least one evidence report on the current machine |
| `diagnostic-only` | Launch/capture/report path exists, but performance or stability is not yet an acceptance target |
| `deferred-rtx` | Real support claim is intentionally deferred to the `RTX 4080M` machine |

## Wrapper Guidance

| Title shape | Candidate wrapper hint | Why |
|-------------|------------------------|-----|
| Legacy 2D / DirectDraw-leaning presentation | `cnc-ddraw` | Often used to modernize old present/display behavior on Windows |
| Older DirectX 3D presentation | `dgvoodoo2` | Often used as a translation/wrapper path for older DirectX games |

**Inference from sources:** `Icewind Dale II` is the strongest early candidate for a `cnc-ddraw`-style hint; `Heroes IV` and possibly `Might and Magic VII` are better fits for a `dgvoodoo2` first-pass hint; `TimeShift` should start with native settings and only receive a wrapper hint if local present/capture proves unstable.

## Validation Architecture

### Test Framework

| Property | Value |
|----------|-------|
| Framework | CTest |
| Config file | `CMakeLists.txt` |
| Quick run command | `ctest --test-dir build --output-on-failure -L smoke -C Debug` |
| Full suite command | `ctest --test-dir build --output-on-failure -C Debug` |
| Expected smoke additions | `smoke_compatibility_probe`, `smoke_support_matrix_contract` |

### Phase Requirements -> Test Map

| Req ID | Behavior | Test Type | Automated Command | File Exists? |
|--------|----------|-----------|-------------------|--------------|
| COMP-01 | Compatibility profiles and probe flow emit deterministic evidence metadata for target games | smoke | `ctest --test-dir build --output-on-failure -R smoke_compatibility_probe -C Debug` | no - created in phase |
| COMP-01 | Support matrix and launcher-facing compatibility hints reflect profile/report data honestly | smoke | `ctest --test-dir build --output-on-failure -R smoke_support_matrix_contract -C Debug` | no - created in phase |

## Sources

### Primary (HIGH confidence)

- `dgVoodoo2` README / official release materials - https://dege.freeweb.hu/dgVoodoo2/dgVoodoo2/
- `cnc-ddraw` project page - https://www.moddb.com/mods/cc-shockwave/addons/cnc-ddraw
- Existing project code in `src/config/game_catalog.cpp`, `src/session/session_orchestrator.cpp`, `src/tools/benchmark_cli.cpp`, and `src/runtime/runtime_app.cpp`

### Secondary (MEDIUM confidence)

- `TimeShift` system-spec / era reference - https://www.mobygames.com/game/31523/timeshift/specs/
- `Icewind Dale II` system-spec / era reference - https://www.mobygames.com/game/7025/icewind-dale-ii/specs/
- `Heroes of Might and Magic IV` system-spec / era reference - https://www.mobygames.com/game/5388/heroes-of-might-and-magic-iv/specs/
- Community report of modern display/black-screen trouble for `Icewind Dale II` - https://forums.beamdog.com/discussion/87631/icewind-dale-2-black-screen-on-launch

## Bottom Line

Phase 5 should succeed by making support explicit and repeatable:

1. Add per-game compatibility profiles with honest support tiers.
2. Produce evidence reports instead of hand-wavy "it worked once" notes.
3. Use the current `Ultra9` to validate the slow titles first.
4. Keep `TimeShift` truthful as a diagnostic or deferred-RTX title until the `4080M` machine is ready.
