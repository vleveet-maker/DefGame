# Phase 1: Baseline Capture - Research

**Researched:** 2026-03-16
**Domain:** Windows-native capture/present runtime and baseline telemetry
**Confidence:** MEDIUM

## Summary

Phase 1 should stay brutally focused on a measurable baseline runtime: capture a real window or monitor, keep the frame on the GPU, present it in a dedicated viewer window, and measure what the loop costs before any AI is added. For this phase, the safest path is a D3D11-centered implementation because both `Windows.Graphics.Capture` and DXGI desktop duplication naturally hand back GPU surfaces that can stay inside the same device graph.

The practical recommendation is to treat Windows Graphics Capture as the first-choice backend for desktop and window capture, keep `IDXGIOutput5::DuplicateOutput1` as the explicit fallback for legacy/fullscreen cases, and use a flip-model swap chain for the preview/output window. Telemetry should be based on `QueryPerformanceCounter` plus DXGI present statistics where available; phase 1 does not need font rendering, in-process overlays, or AI inference.

**Primary recommendation:** Build a D3D11 runtime with WGC primary capture, DXGI duplication fallback, flip-model presentation, and QPC-based metrics before touching diffusion.

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|-----------------|
| PIPE-01 | DefGame can capture frames from a supported running game and keep a real-time session loop alive | WGC + DXGI duplication provide the capture side, D3D11 texture handoff keeps the hot path on GPU, and a flip-model presenter gives a dedicated output path |
| ADAPT-03 | User can see the FPS and latency metrics needed to judge whether the session is playable | QPC timestamps, DXGI frame statistics, and a benchmark CLI provide visible and machine-readable metrics without adding heavy UI dependencies |
</phase_requirements>

## Standard Stack

### Core

| Library | Version | Purpose | Why Standard |
|---------|---------|---------|--------------|
| Windows Graphics Capture + desktop interop | Windows 10 1903+ / current SDK docs | Primary capture backend for window/monitor capture | Microsoft exposes desktop-ready `GraphicsCaptureItem` interop for Win32 and the capture frame pool already operates on D3D11 surfaces |
| DXGI Desktop Duplication (`IDXGIOutput5::DuplicateOutput1`) | DXGI 1.5+ | Fallback backend for fullscreen and legacy cases | Microsoft documents `DuplicateOutput1` as the duplication path that can preserve the original fullscreen back-buffer format and avoid unnecessary conversion |
| Direct3D 11 + DXGI | Current Windows SDK | Shared device graph for capture surfaces and presenter | WGC frame pools and duplication surfaces are easiest to keep GPU-resident with a single D3D11 device |
| C++20 + MSVC | Current Visual Studio toolchain | Native low-latency control path | Keeps the hot path close to Win32, COM, DXGI, and D3D APIs without a Python runtime in the frame loop |

### Supporting

| Library | Version | Purpose | When to Use |
|---------|---------|---------|-------------|
| CMake + CTest | Current stable 3.x line | Build orchestration and smoke automation | Use from task 1 so every later task has an automated verification path |
| `QueryPerformanceCounter` | Win32 API | High-resolution frame boundary timestamps | Use for capture-start, present-submit, and benchmark sampling |
| `DXGI_FRAME_STATISTICS` / `IDXGISwapChain::GetFrameStatistics` | DXGI | Present-side counters and sync stats | Use opportunistically when the swap chain exposes stats; fall back to QPC-only latency when unsupported |
| `Microsoft::WRL::ComPtr` | Windows SDK | COM lifetime management | Good enough for phase 1 without adding another dependency manager decision |

### Alternatives Considered

| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| WGC-first capture | DXGI-only capture | DXGI-only is simpler conceptually but weaker as the default path for modern windowed/desktop capture |
| D3D11 device graph | D3D12-first runtime | D3D12 can be valuable later, but phase 1 needs the shortest path to reliable WGC + duplication interop |
| Viewer-window metrics | DirectWrite/ImGui on-frame overlay | Richer visuals, but more dependencies and more rendering work before the baseline loop is proven |

## Architecture Patterns

### Recommended Project Structure

```text
src/
|-- app/                 # process entry, CLI flags, bootstrap
|-- runtime/             # session loop and backend selection
|-- capture/             # WGC + DXGI duplication implementations
|-- presentation/        # viewer window, swap chain, blit/present
|-- telemetry/           # frame samples, rolling metrics, title/status formatter
|-- tools/               # benchmark CLI
`-- tests/smoke/         # short-running runtime and telemetry checks
```

### Pattern 1: Single D3D11 Device for Capture and Present

**What:** Use one D3D11 device/context pair for capture backends and the viewer presenter.
**When to use:** Immediately in phase 1.
**Why:** It avoids needless texture translation and keeps GPU residency straightforward.

### Pattern 2: Backend Selector with Explicit Reason Codes

**What:** Model capture backend selection as `auto | wgc | dxgi`, and log which path was chosen and why.
**When to use:** In the first baseline runtime.
**Why:** Target games will differ; phase 1 needs observability, not silent magic.

### Pattern 3: Metrics at Real Frame Boundaries

**What:** Stamp each frame at capture start and present submission, then keep rolling stats over the latest fixed window.
**When to use:** As soon as the loop exists.
**Why:** It gives both visible developer feedback and a foundation for later adaptive-quality rules.

### Anti-Patterns to Avoid

- **CPU readback in the hot path:** do not map textures to the CPU just to debug or copy frames around.
- **Game-window overlay work in phase 1:** show baseline output and metrics in the DefGame viewer window, not inside the game.
- **Backend auto-magic without logging:** if auto mode falls back, the user and later phases must be able to see it.

## Don't Hand-Roll

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Win32 capture item creation | GDI hooks or window scraping | `IGraphicsCaptureItemInterop::CreateForWindow` / `CreateForMonitor` | Desktop interop is the documented Win32 entry point for WGC |
| Fullscreen fallback capture | Ad-hoc screen copy code | `IDXGIOutput5::DuplicateOutput1` | Official duplication path is GPU-oriented and handles more legacy/fullscreen scenarios |
| Frame timing | Low-resolution timers or sleep-based estimates | `QueryPerformanceCounter` + DXGI statistics | Gives sub-microsecond timer resolution and ties metrics to real frame events |
| Smoke verification | Manual "it looked fine" checks | CTest-driven smoke executables and CLI report assertions | Phase 1 must produce repeatable numbers, not just impressions |

**Key insight:** The hardest part of phase 1 is not rendering pixels; it is preserving a trustworthy, low-overhead data path and measuring it honestly.

## Common Pitfalls

### Pitfall 1: Assuming WGC Desktop Interop Works Like UWP Samples

**What goes wrong:** The runtime is designed around picker-based UWP examples and stalls when integrating into a Win32 desktop process.
**Why it happens:** WGC docs often start from the UWP namespace view, while desktop apps need the interop interface.
**How to avoid:** Build around `IGraphicsCaptureItemInterop` and treat window/monitor handles as the phase-1 entry points.
**Warning signs:** Capture code depends on a picker before the session loop even exists.

### Pitfall 2: Forgetting DXGI Duplication Constraints

**What goes wrong:** Duplication creation fails or silently converts formats in fullscreen scenarios.
**Why it happens:** `DuplicateOutput1` requires the device to come from the correct adapter and expects a supported scan-out format list.
**How to avoid:** Create duplication from the display adapter that owns the target output and always include `DXGI_FORMAT_B8G8R8A8_UNORM` in the supported format list.
**Warning signs:** `E_INVALIDARG`, `DXGI_ERROR_UNSUPPORTED`, or unexplained color/format changes.

### Pitfall 3: Flip-Model Presenter Misconfiguration

**What goes wrong:** Presentation works but adds avoidable latency or breaks after window/fullscreen transitions.
**Why it happens:** Bitblt-era assumptions leak into the presenter, or the swap chain is not configured as a flip model with multiple buffers.
**How to avoid:** Use flip-model swap effects, buffer count >= 2, and make resize/fullscreen transitions explicit in presenter code.
**Warning signs:** Preview window behaves differently after resize or runs with unstable frame pacing.

### Pitfall 4: Metrics Based Only on "Loop Time"

**What goes wrong:** Reported FPS looks acceptable, but the numbers do not reflect capture-to-present reality.
**Why it happens:** Metrics are sampled only around the outer loop and ignore actual capture or present boundaries.
**How to avoid:** Stamp capture start and present submit separately; use DXGI frame stats when available and clearly label fallback metrics.
**Warning signs:** Metrics stay suspiciously stable even when the backend changes.

## Code Examples

Verified phase-1 contracts should look more like this than like a monolithic game tool:

### Capture Backend Contract

```cpp
enum class CaptureBackendKind { Auto, Wgc, DxgiDuplication };

struct FramePacket {
  Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
  DXGI_FORMAT format;
  uint32_t width;
  uint32_t height;
  bool rotated;
};

class ICaptureBackend {
public:
  virtual bool initialize(const RuntimeConfig& config) = 0;
  virtual bool tryAcquireFrame(FramePacket& frame, uint32_t timeout_ms) = 0;
  virtual void shutdown() = 0;
  virtual ~ICaptureBackend() = default;
};
```

### Telemetry Boundary Contract

```cpp
struct FrameSample {
  uint64_t frame_id;
  int64_t capture_qpc;
  int64_t present_submit_qpc;
  uint64_t present_count;
};
```

## State of the Art

| Old Approach | Current Approach | Impact |
|--------------|------------------|--------|
| One capture API for everything | WGC primary with DXGI duplication fallback | Better fit for mixed modern + legacy title behavior |
| Bitblt-style preview assumptions | Flip-model viewer window | Better presentation efficiency and lower preview overhead |
| Ad-hoc logging only | QPC + DXGI-backed frame metrics + CLI report | Gives numbers that later adaptive logic can consume |

## Open Questions

1. **Which target games require a forced DXGI path?**
   - What we know: old fullscreen titles are the highest-risk cases.
   - What's unclear: whether TimeShift and Heroes IV behave differently under WGC.
   - Recommendation: expose `--backend` override in phase 1 and log per-title results.

2. **How reliable is `GetFrameStatistics` on the target laptop path?**
   - What we know: DXGI provides frame statistics, but availability varies by presentation mode.
   - What's unclear: whether hybrid/full-screen optimised laptop paths expose useful data consistently.
   - Recommendation: always record QPC-based latency, and treat DXGI stats as additive rather than mandatory.

3. **Should phase 1 draw text in-frame or keep metrics in the window title/CLI?**
   - What we know: the requirement is visibility, not visual polish.
   - What's unclear: whether adding a text rendering dependency is worth it before AI work.
   - Recommendation: keep phase 1 metrics in the viewer title and benchmark JSON, then revisit richer overlays later.

## Validation Architecture

### Test Framework

| Property | Value |
|----------|-------|
| Framework | CTest (from CMake) |
| Config file | none - defined in `CMakeLists.txt` |
| Quick run command | `ctest --test-dir build --output-on-failure -L smoke` |
| Full suite command | `ctest --test-dir build --output-on-failure` |

### Phase Requirements -> Test Map

| Req ID | Behavior | Test Type | Automated Command | File Exists? |
|--------|----------|-----------|-------------------|--------------|
| PIPE-01 | Runtime boots, selects a capture backend, and presents frames from a desktop/test source | smoke | `ctest --test-dir build --output-on-failure -R smoke_runtime_boot` | no - created in phase |
| ADAPT-03 | Runtime exports FPS/latency metrics to a visible/reportable contract | smoke | `ctest --test-dir build --output-on-failure -R smoke_metrics_pipeline` | no - created in phase |

### Sampling Rate

- **Per task commit:** `ctest --test-dir build --output-on-failure -L smoke`
- **Per wave merge:** `ctest --test-dir build --output-on-failure`
- **Phase gate:** both smoke tests green plus one benchmark JSON export run

### Wave 0 Gaps

- `tests/smoke/runtime_boot_smoke.cpp` - proves PIPE-01 startup contract
- `tests/smoke/metrics_pipeline_smoke.cpp` - proves ADAPT-03 metrics contract
- `CMakeLists.txt` with `include(CTest)` and `enable_testing()` - establishes the automation path

## Sources

### Primary (HIGH confidence)

- Microsoft Learn: Windows.Graphics.Capture namespace - https://learn.microsoft.com/en-us/uwp/api/windows.graphics.capture?view=winrt-26100
- Microsoft Learn: `IGraphicsCaptureItemInterop` - https://learn.microsoft.com/en-us/windows/win32/api/windows.graphics.capture.interop/nn-windows-graphics-capture-interop-igraphicscaptureiteminterop
- Microsoft Learn: `IDXGIOutput5::DuplicateOutput1` - https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_5/nf-dxgi1_5-idxgioutput5-duplicateoutput1
- Microsoft Learn: Desktop Duplication API - https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/desktop-dup-api
- Microsoft Learn: `QueryPerformanceCounter` - https://learn.microsoft.com/en-us/windows/win32/api/profileapi/nf-profileapi-queryperformancecounter
- Microsoft Learn: `DXGI_FRAME_STATISTICS` - https://learn.microsoft.com/en-us/windows/win32/api/dxgi/ns-dxgi-dxgi_frame_statistics
- Microsoft Learn: flip-model guidance - https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/for-best-performance--use-dxgi-flip-model

### Secondary (MEDIUM confidence)

- Project-level DefGame research in `.planning/research/STACK.md`, `.planning/research/ARCHITECTURE.md`, and `.planning/research/PITFALLS.md`

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH - based on Microsoft API docs for the exact capture/present primitives involved
- Architecture: MEDIUM - API choices are clear, but exact per-game behavior still needs measurement on target titles
- Pitfalls: HIGH - the failure modes are directly documented or strongly implied by the platform APIs

**Research date:** 2026-03-16
**Valid until:** 2026-04-15
