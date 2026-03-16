# Architecture Research

**Domain:** Windows-first real-time game frame enhancement wrapper
**Researched:** 2026-03-16
**Confidence:** MEDIUM

## Standard Architecture

### System Overview

```text
+-----------------------------------------------------------+
|                    Launcher / Session UI                  |
|  game select | GPU profile | style prompt | start/stop    |
+------------------------+----------------------------------+
                         |
+------------------------v----------------------------------+
|                  Session Orchestrator                     |
| launch game | attach capture backend | apply profile      |
+-------------+------------------------+--------------------+
              |                        |
+-------------v-----+     +------------v--------------------+
| Capture Backend   |     | Capability / Profile Resolver   |
| WGC primary       |     | GPU tier | game class | presets |
| DXGI fallback     |     +------------+--------------------+
+-------------+------------------------+
              |
+-------------v---------------------------------------------+
|                  Real-Time GPU Pipeline                   |
| preprocess -> downscale -> one-step inference ->          |
| temporal smoothing -> upscale -> compose/present          |
+-------------+---------------------------------------------+
              |
+-------------v--------------------+  +---------------------+
| Presenter / Main Display Output  |  | Telemetry / Logs    |
| low-latency present path         |  | FPS, frame time     |
+----------------------------------+  +---------------------+
```

### Component Responsibilities

| Component | Responsibility | Typical Implementation |
|-----------|----------------|------------------------|
| Launcher UI | Собирает game/GPU/prompt input и управляет сессией | Qt/desktop UI или очень тонкий native shell |
| Session Orchestrator | Стартует игру, собирает runtime graph, переключает presets | Собственный application layer |
| Capture Backend | Получает кадры из игры/экрана | WGC primary + DXGI duplication fallback |
| GPU Pipeline | Делает preprocess/inference/stabilize/upscale | D3D textures + ORT/TensorRT-backed inference |
| Presenter | Показывает результат на основном экране с минимальной лишней синхронизацией | Native present path |
| Telemetry | Измеряет FPS/latency, питает adaptive control loop | Lightweight metrics module |

## Recommended Project Structure

```text
src/
|-- app/                # launcher, session lifecycle, config loading
|-- capture/            # WGC and DXGI backends
|-- pipeline/           # preprocess, inference, stabilization, upscale
|-- profiles/           # GPU/game capability rules and presets
|-- presentation/       # swapchain/present/output management
|-- telemetry/          # FPS, latency, timing, logging
|-- platform/windows/   # Win32, Direct3D, COM interop helpers
`-- tests/              # smoke, profile, benchmark, compatibility tests
```

### Structure Rationale

- **capture/** отдельно от **presentation/**, чтобы можно было менять backend захвата без переписывания output path.
- **profiles/** выносится отдельно, потому что game-aware и GPU-aware rules неизбежно разрастутся.
- **telemetry/** отделяется от **pipeline/**, чтобы adaptive logic не был размазан по inference коду.

## Architectural Patterns

### Pattern 1: GPU-Resident Frame Graph

**What:** Кадр по возможности не покидает GPU с момента захвата до момента вывода.
**When to use:** Всегда, когда речь идет о playable real-time enhancement.
**Trade-offs:** Сложнее дебажить и больше platform-specific interop, но это окупается по latency.

### Pattern 2: Capability Negotiation Before Launch

**What:** Перед стартом строится session profile из GPU tier, game class и выбранного prompt/style режима.
**When to use:** Когда качество не может быть одинаковым для всех игр.
**Trade-offs:** Нужно поддерживать profile matrix, зато runtime не делает хаотичных решений на каждом кадре.

### Pattern 3: Safe Degradation Instead of Hard Failure

**What:** При превышении latency budget система переходит на lighter preset / bypass mode, а не просто ломает сессию.
**When to use:** Всегда, когда пользователь играет, а не рендерит офлайн.
**Trade-offs:** Нужно проектировать fallback paths заранее, но это критично для реальной играбельности.

## Data Flow

### Request Flow

```text
[User presses Start]
    |
[Launcher UI] -> [Session Orchestrator] -> [Capture Backend]
    |                    |                     |
    |                    v                     v
    |             [Profile Resolver]    [GPU Frame Acquire]
    |                    |                     |
    `------------------> [Pipeline Graph] --> [Presenter]
                                         |
                                         `--> [Telemetry]
```

### State Management

```text
[Session State]
    ^
    |
[UI] <-> [Commands] -> [Reducers / Runtime Mutations] -> [Session State]
```

### Key Data Flows

1. **Session setup flow:** UI собирает игру, prompt и GPU preset, после чего orchestrator собирает runtime graph.
2. **Frame processing flow:** Capture backend отдает GPU frame в preprocess/inference/upscale/present path.
3. **Adaptation flow:** Telemetry обновляет показатели, а profile logic решает, держим ли текущий preset или деградируем.

## Scaling Considerations

| Scale | Architecture Adjustments |
|-------|--------------------------|
| Personal MVP | Один desktop runtime, минимум абстракций, жёсткий focus на NVIDIA + Windows |
| Small enthusiast release | Нужны сохраненные per-game profiles, crash logs, broader compatibility table |
| Broad product | Понадобятся vendor-neutral inference paths, installer/update system, larger compatibility matrix |

### Scaling Priorities

1. **First bottleneck:** memory movement and synchronization between capture/inference/present.
2. **Second bottleneck:** per-game compatibility hacks; их нельзя размазывать по всему codebase.

## Anti-Patterns

### Anti-Pattern 1: CPU Bounce Pipeline

**What people do:** Копируют кадр на CPU между захватом, preprocess и inference.
**Why it's wrong:** Съедает latency budget и делает 20 FPS shooter-target менее достижимым.
**Do this instead:** Проектировать pipeline вокруг GPU textures и минимального числа sync points.

### Anti-Pattern 2: One Global Quality Preset

**What people do:** Пытаются использовать один и тот же quality mode для Heroes IV и TimeShift.
**Why it's wrong:** Игры с разным темпом и кадровой нагрузкой требуют разного processing budget.
**Do this instead:** Держать explicit game classes and override rules.

## Integration Points

### External Services

| Service | Integration Pattern | Notes |
|---------|---------------------|-------|
| Windows capture APIs | Direct Win32 / COM interop | Нужны WGC primary и DXGI fallback |
| ONNX Runtime / TensorRT | Native runtime binding | Проверять model export и operator coverage заранее |
| NVIDIA encode stack (future) | Optional output branch | Только после стабилизации main-screen path |

### Internal Boundaries

| Boundary | Communication | Notes |
|----------|---------------|-------|
| app <-> capture | explicit session contracts | UI не должен знать о низкоуровневых texture details |
| capture <-> pipeline | GPU frame contract | Форматы и размеры должны быть нормализованы |
| pipeline <-> telemetry | sampled metrics/events | Нельзя блокировать hot path тяжелым logging |

## Sources

- Microsoft Learn capture API docs
- ONNX Runtime TensorRT provider docs
- Hugging Face SDXL Turbo docs
- StreamDiffusion official repository

---
*Architecture research for: Windows-first real-time game frame enhancement wrapper*
*Researched: 2026-03-16*
