# Phase 3: AI Main Path - Research

**Researched:** 2026-03-17
**Domain:** One-step enhancement path, external model contract, ONNX Runtime provider strategy
**Confidence:** MEDIUM

## Summary

Phase 3 should add a real AI main-screen path without collapsing the existing measured runtime. The most practical stack for the target machine is `ONNX Runtime` on Windows with a `TensorRT` execution-provider attempt for RTX hardware, a `CPU` fallback path for functional validation, and an explicit `bypass` mode when provider or model startup is unsafe. Because real model weights stay outside the repository and per-machine provider dependencies vary, the runtime also needs deterministic stub profiles for automated smoke coverage.

The key implementation decision is to make `config/inference_profiles.ini` the single source of truth for model path, internal resolution, provider preference, and fallback policy. The runtime then resolves `baseline`, `ai`, and `bypass` as explicit pipeline modes, rather than mixing fallback behavior into ad-hoc flags. This keeps the benchmark story honest: every run can report which mode actually executed, which provider ended up active, which model identifier was selected, and why the runtime degraded.

**Primary recommendation:** Use the ONNX Runtime GPU Windows package for deployment, attempt `TensorRT` first for external RTX-suitable ONNX artifacts, fall back to `CPU` when allowed, and keep `stub://...` model paths as the contract-test path until a local exported one-step diffusion artifact is installed on the machine.

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|-----------------|
| PIPE-02 | DefGame can run a low-step AI enhancement path and present the enhanced image on the main display | Runtime-side `ai` pipeline mode plus external model configuration provides a measurable, main-screen enhancement path |
| PIPE-03 | DefGame can switch to a lighter fallback or bypass mode instead of hard-failing when the selected enhancement profile is too heavy | Provider-aware degradation (`tensorrt -> cpu -> bypass`) and benchmark-visible fallback reasons make failure explicit and recoverable |
</phase_requirements>

## Standard Stack

### Core

| Library | Version | Purpose | Why Standard |
|---------|---------|---------|--------------|
| ONNX Runtime GPU Windows | 1.20.1 | External ONNX inference host with CPU and TensorRT provider support on Windows | Gives a single runtime surface for CPU-functional and RTX-oriented execution paths |
| D3D11 runtime path | Current Windows SDK | Capture, readback, upload, and presentation plumbing | Reuses the existing measured DefGame hot path instead of introducing a second graphics stack |
| INI-backed inference profile catalog | In-repo | Model path, provider policy, internal resolution, and CPU fallback rules | Keeps model deployment editable without baking machine-specific paths into code |
| CTest smoke harness | In-repo | Contract verification for baseline/ai/bypass modes and benchmark JSON | Lets Phase 3 prove behavior without committing real weights |

### Model Shortlist

| Candidate | Why it matters | Fit for Phase 3 |
|-----------|----------------|-----------------|
| `stabilityai/sdxl-turbo` | Stronger prompt quality in a 1-step family, intended for real-time generation | Best research target for the RTX path after export/packaging into a local ONNX/TensorRT artifact |
| `stabilityai/sd-turbo` | Smaller 1-step family with fixed 512x512 orientation | Reasonable fallback family for lower internal resolutions or smaller experimental exports |
| `stabilityai/sdxl-turbo-tensorrt` | Signals a TensorRT-optimized deployment path exists for SDXL Turbo class models | Good reference point for the external local model packaging strategy on RTX hardware |

**Inference from sources:** the public Hugging Face model cards expose diffusers-oriented repos, not a single drop-in runtime graph that DefGame can consume directly. For this project, the usable production artifact must be an externally prepared local ONNX/TensorRT img2img-style package that matches the runtime contract below.

## Runtime Model Contract

### DefGame Contract for Phase 3

- **Model location:** external local path from `config/inference_profiles.ini`
- **Repository policy:** weights and exported engines are not committed to the repo
- **Supported runtime modes:** `baseline`, `ai`, `bypass`
- **Provider policy:** `auto`, `tensorrt`, `cpu`
- **Internal resolutions:** profile-controlled per tier (`ultra`, `high`, `balanced`, `safe`)
- **Failure conditions:** missing config, empty model path, missing external file, provider/session init failure, or mid-run processing failure

### Current Runtime Assumptions

- Stub profiles use `model_path=stub://...` and intentionally execute through the deterministic CPU stub processor.
- External ONNX execution currently assumes a single image tensor input and single tensor output; this is appropriate for contract testing and exported image-to-image style artifacts, but raw multi-component diffusion repos still require packaging/export work outside the repo.
- Session prompt text is preserved end-to-end; the stub path uses it immediately, while production prompt-conditioned exports still need to match the runtime contract of the installed local model artifact.

## Recommended Profile Defaults

| Tier | Internal Resolution | Preferred Provider | Fallback | Usage |
|------|---------------------|--------------------|----------|-------|
| `ultra` | `960x540` | `tensorrt` | `cpu` | Slow or lower-FPS games on RTX 4080M |
| `high` | `864x486` | `tensorrt` | `cpu` | Main RTX quality target when budget allows |
| `balanced` | `720x405` | `tensorrt` | `cpu` | Default playability-oriented profile |
| `safe` | `640x360` | `cpu` | `cpu` | Functional fallback and lower-risk benchmark path |

## Sources

### Primary (HIGH confidence)

- ONNX Runtime TensorRT EP docs - https://onnxruntime.ai/docs/execution-providers/TensorRT-ExecutionProvider.html
- ONNX Runtime EP overview - https://onnxruntime.ai/docs/execution-providers
- `stabilityai/sd-turbo` model card - https://huggingface.co/stabilityai/sd-turbo
- `stabilityai/sdxl-turbo` model card - https://huggingface.co/stabilityai/sdxl-turbo
- `stabilityai/sdxl-turbo-tensorrt` model card - https://huggingface.co/stabilityai/sdxl-turbo-tensorrt

### Secondary (MEDIUM confidence)

- Existing Phase 1 and Phase 2 summaries in `.planning/phases/01-baseline-capture/` and `.planning/phases/02-session-shell/`
- Current runtime shape in `src/runtime/runtime_app.cpp`, `src/tools/benchmark_cli.cpp`, and `src/session/session_orchestrator.cpp`

## Bottom Line

Phase 3 should be judged as successful when DefGame can:

1. Start an explicit AI pipeline from the existing runtime.
2. Read model/provider policy from one external config.
3. Tell the truth about whether TensorRT, CPU, or bypass actually ran.
4. Stay testable even before real local weights are installed.
