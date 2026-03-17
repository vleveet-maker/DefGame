# Phase 4: Adaptive Profiles - Research

**Researched:** 2026-03-17
**Domain:** Capability-aware profile selection, game pacing classification, and telemetry-guided adaptive policy
**Confidence:** MEDIUM

## Summary

Phase 4 should turn the current fixed `profile_tier` choice into a policy decision that combines three inputs: the hardware execution lane, the selected game's pacing class, and the user's bias override. The most important product reality for this phase is the current test environment: `Ultra9` without a discrete RTX GPU. That means the adaptive system must treat the present machine as a `CPU-functional` lane and choose `safe cpu` or `bypass` honestly, not pretend that an NPU path already exists.

The clean architecture is to separate adaptation into a policy layer instead of scattering heuristics through the launcher and runtime. A dedicated resolver should consume adapter metadata, curated game metadata, and a small rules table, then emit an effective launch decision: `pipeline_mode`, `provider`, `profile_tier`, and a human-readable reason. Runtime telemetry should then act as a guardrail, not the first classifier: after a short warmup window, the system may step down once if measured FPS/latency breaks the budget for the selected game class.

**Primary recommendation:** Build Phase 4 around a deterministic adaptive resolver with explicit `cpu-functional`, `integrated-safe`, and `rtx-discrete` lanes; extend the game catalog with pacing metadata; store policy in a separate adaptive rules config; and defer real `NPU` backend work to a future phase.

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|-----------------|
| ADAPT-01 | DefGame can choose quality presets based on detected GPU capability | Adapter metadata plus an execution-lane resolver can map current hardware to `rtx`, `integrated`, or `cpu-functional` policy buckets |
| ADAPT-02 | DefGame can choose different quality presets based on the selected game or game class | Curated per-title pacing metadata plus a rules table can distinguish `fast` vs `slow` workloads before launch |
</phase_requirements>

## Current Constraints

- The current machine is `Ultra9` without the target `4080M`, so Phase 4 must optimize for truthful CPU-safe behavior during development.
- Phase 3 already records `provider`, `fallback_reason`, `ai_active`, `fps_avg`, and `latency_ms_avg`, which gives Phase 4 enough signal to make bounded downgrade decisions.
- No real `NPU` execution provider exists in the repo today. Treating NPU as "CPU-functional for now" avoids planning against a backend that does not exist.

## Standard Stack

### Core

| Component | Purpose | Why it fits |
|-----------|---------|-------------|
| Existing `GpuAdapterEntry` catalog | Hardware capability input | Already provides VRAM and adapter identity; Phase 4 can enrich it into execution lanes |
| Existing `ConfiguredGame` catalog | Game-specific policy input | Already owns per-title config and can be extended with pacing metadata |
| New adaptive rules config | Central policy table | Keeps game/Hardware -> profile mapping editable instead of hard-coded |
| Runtime telemetry snapshots | Warmup feedback loop | Lets Phase 4 correct overly aggressive selections without inventing a second metrics path |

### Recommended New Data Model

| Surface | Proposed additions | Why |
|---------|--------------------|-----|
| `config/games.ini` | `pace_class`, `cpu_profile`, `rtx_profile`, optional `allow_bypass_on_cpu` | Per-title metadata belongs with the title list |
| `config/adaptive_rules.ini` | Rule table keyed by `execution_lane + pace_class + user_bias` | Keeps policy changes out of code |
| `GpuAdapterEntry` or a derived struct | `execution_lane`, `is_integrated`, `supports_rtx_path` | Phase 4 needs more than a raw VRAM tier |
| Session manifest/report | `effective_pipeline_mode`, `effective_provider`, `effective_profile_tier`, `adaptive_reason`, `override_mode` | Later debugging and compatibility work need to know what the resolver chose |

## Architecture Patterns

### Pattern 1: Treat Capability as an Execution Lane, Not Just VRAM

**What:** resolve hardware into policy buckets such as `rtx-discrete`, `integrated-safe`, and `cpu-functional`.
**Why:** current `quality_tier` by VRAM alone is too weak for a machine that may have no discrete GPU but can still run the app.

### Pattern 2: Curated Game Pacing Beats Runtime Guesswork

**What:** store a simple per-title pacing class like `fast`, `slow`, or `turn-based`.
**Why:** the target games are known and small in number; deterministic metadata is safer than trying to infer genre from live telemetry.

### Pattern 3: Telemetry as a Governor

**What:** allow one bounded downgrade after warmup if FPS/latency misses the budget.
**Why:** adaptation should stay understandable and testable; continuous oscillation belongs to a later, more advanced controller if ever needed.

### Pattern 4: Override as Bias, Not Hardware Spoofing

**What:** user override should say "prefer speed" or "prefer quality", not fake a different GPU.
**Why:** this keeps the UX honest and lets the same resolver logic work on both Ultra9 and 4080M.

### Anti-Patterns to Avoid

- Building Phase 4 around a non-existent NPU backend.
- Treating benchmark telemetry as the only source of game classification.
- Letting runtime bounce endlessly between profiles when FPS fluctuates.
- Encoding adaptive rules directly in launcher UI code.

## Recommended Policy Shape

### Execution Lanes

| Lane | Intended machine | Default behavior |
|------|------------------|------------------|
| `rtx-discrete` | Future 4080M machine | Prefer `ai+tensorrt`, allow `balanced/high/ultra` based on game pace |
| `integrated-safe` | Machines with only integrated graphics | Prefer `ai+cpu` at `safe` for slow titles, bypass for fast titles when needed |
| `cpu-functional` | Current Ultra9 development lane | Use `safe cpu` for slow titles, allow bypass or `safe` for fast titles, optimize for correctness not FPS |

### Game Pace Classes

| Class | Target titles | Policy intent |
|-------|---------------|---------------|
| `fast` | `TimeShift` | Bias toward speed and graceful degradation |
| `slow` | `Icewind Dale II`, `Might and Magic VII`, `Heroes IV` | Bias toward better image quality, since frame pressure is lower |

### User Bias Overrides

| Override | Meaning |
|----------|---------|
| `auto` | Use the resolver's default rule |
| `prefer-speed` | Step down one quality notch or prefer bypass sooner |
| `prefer-quality` | Step up one notch when lane permits, never beyond safe provider constraints |

## Validation Architecture

### Test Framework

| Property | Value |
|----------|-------|
| Framework | CTest |
| Config file | `CMakeLists.txt` |
| Quick run command | `ctest --test-dir build --output-on-failure -L smoke -C Debug` |
| Full suite command | `ctest --test-dir build --output-on-failure -C Debug` |

### Phase Requirements -> Test Map

| Req ID | Behavior | Test Type | Automated Command | File Exists? |
|--------|----------|-----------|-------------------|--------------|
| ADAPT-01 | Resolver chooses different effective profiles for `cpu-functional` vs `rtx-discrete` capability lanes | smoke | `ctest --test-dir build --output-on-failure -R smoke_adaptive_profile_resolver -C Debug` | no - created in phase |
| ADAPT-02 | Resolver and launcher/session flow choose different policies for `fast` vs `slow` games and allow override | smoke | `ctest --test-dir build --output-on-failure -R smoke_adaptive_session_policy -C Debug` | no - created in phase |

## Sources

### Primary (HIGH confidence)

- Microsoft Learn: `IDXGIAdapter1::GetDesc1` - https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgiadapter1-getdesc1
- Microsoft Learn: `IDXGIFactory6::EnumAdapterByGpuPreference` - https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_6/nf-dxgi1_6-idxgifactory6-enumadapterbygpupreference
- ONNX Runtime execution providers overview - https://onnxruntime.ai/docs/execution-providers

### Secondary (MEDIUM confidence)

- Phase 2 launcher/session docs in `.planning/phases/02-session-shell/`
- Phase 3 runtime/benchmark docs in `.planning/phases/03-ai-main-path/`
- Current code in `src/gpu/adapter_catalog.cpp`, `src/config/game_catalog.cpp`, `src/session/session_request.cpp`, and `src/runtime/runtime_app.cpp`

## Bottom Line

Phase 4 should make the product smarter, not more magical:

1. Pick a truthful effective profile from hardware lane + game pace + user bias.
2. Work correctly on the current Ultra9 machine without inventing NPU support.
3. Preserve enough metadata that 4080M validation later becomes mechanical instead of guesswork.
