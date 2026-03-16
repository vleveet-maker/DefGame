# Project Research Summary

**Project:** DefGame
**Domain:** Windows-first real-time AI enhancement shell for old PC games
**Researched:** 2026-03-16
**Confidence:** MEDIUM

## Executive Summary

DefGame относится не к обычным desktop launchers и не к офлайновым diffusion tools, а к latency-sensitive runtime systems. Для такого продукта эксперты обычно разделяют горячий путь на capture -> GPU preprocessing -> lightweight inference -> present и всеми силами избегают CPU round-trips. Это делает Windows-native capture/presentation и NVIDIA-optimized inference гораздо важнее, чем богатый UI или "идеальная" модель с первого дня.

Наилучший practical path для этого проекта - сначала доказать playable baseline на целевом железе и целевых играх, а уже потом наращивать визуальную сложность. Исследование указывает, что one-step diffusion family и streaming-oriented experiments ближе к цели MVP, чем тяжелые cinematic pipelines. Главные риски: несовместимость capture backend'ов у старых игр, слишком тяжелая модель для live gameplay и flicker/нестабильность во времени.

## Key Findings

### Recommended Stack

Windows-first MVP лучше строить вокруг native hot path: WGC как основной capture API, DXGI duplication как fallback для сложных fullscreen/legacy кейсов, и ONNX Runtime + TensorRT provider для NVIDIA inference deployment. Для быстрых экспериментов над моделями и style behavior стоит держать отдельный research harness на базе StreamDiffusion/diffusers, но production path не должен зависеть от Python на каждом кадре.

**Core technologies:**
- **Windows Graphics Capture**: основной capture backend - официальный Windows API для захвата display/app frames
- **DXGI Desktop Duplication (`DuplicateOutput1`)**: fallback backend - важен для legacy/fullscreen compatibility
- **ONNX Runtime + TensorRT EP**: inference deployment - дает более практичный путь к low-latency RTX runtime
- **One-step diffusion models (SDXL Turbo / SD-Turbo class)**: baseline model family - совпадает с требованием "легкая diffusion-модель в 1 шаг"

### Expected Features

**Must have (table stakes):**
- Управляемый launch/attach flow для выбранных игр
- Main-screen AI output в реальном времени
- GPU/game-aware quality presets
- FPS/latency telemetry и безопасный fallback path

**Should have (competitive):**
- Free-form style prompt перед запуском
- Genre-aware adaptation для медленных игр и shooter-like games
- Temporal stabilization после базовой playable версии

**Defer (v2+):**
- Second-monitor comparison
- Side-by-side recording/export
- Vendor-neutral GPU support

### Architecture Approach

Главная архитектурная идея - разнести session orchestration, capture backend, GPU pipeline, presentation и telemetry в отдельные модули. Capture должен быть pluggable, adaptive quality должен жить в profile system, а presentation path не должен зависеть от тяжелого UI-кода.

**Major components:**
1. **Launcher / Session UI** - выбор игры, prompt, GPU профиля и старт/стоп сессии
2. **Capture + Present Runtime** - получение кадров и их вывод с минимальной задержкой
3. **Adaptive GPU Pipeline** - preprocess, one-step enhancement, stabilization, upscale, fallback decisions

### Critical Pitfalls

1. **CPU round-trips** - держать кадры на GPU, иначе latency budget уйдет слишком быстро
2. **Один preset для всех игр** - нужны разные profile budgets для Heroes IV и TimeShift
3. **Слишком тяжелая модель на старте** - baseline должен быть playable до того, как станет красивым
4. **Один capture backend на все игры** - нужен fallback для legacy/fullscreen compatibility
5. **Temporal flicker** - screenshots могут быть красивыми, а live gameplay неприятным

## Implications for Roadmap

Based on research, suggested phase structure:

### Phase 1: Baseline Capture & Telemetry
**Rationale:** сначала нужно доказать управляемый low-latency runtime без сложной AI-магии.
**Delivers:** baseline capture/present loop и измерение FPS/latency.
**Addresses:** фундамент для adaptive quality и playability validation.
**Avoids:** CPU round-trip and hidden-latency pitfalls.

### Phase 2: Session Shell
**Rationale:** после baseline runtime можно безопасно строить user-facing launch flow.
**Delivers:** выбор игры, GPU и свободного style prompt.
**Uses:** launcher UI and orchestration layer.

### Phase 3: One-Step AI Main Path
**Rationale:** AI enhancement нужно добавлять на уже измеренный runtime.
**Delivers:** working main-screen enhancement path и fallback mode.
**Implements:** core inference component.

### Phase 4: Adaptive Quality Controller
**Rationale:** только после появления AI path можно честно настраивать quality by GPU and game class.
**Delivers:** preset resolver и genre-aware degradation logic.
**Implements:** profile/capability subsystem.

### Phase 5: Target Game Compatibility Pass
**Rationale:** legacy compatibility нельзя "предсказать"; ее нужно целенаправленно закрывать на выбранных играх.
**Delivers:** support matrix и стабильность для 2-3 target games.

### Phase 6: V1 Acceptance Hardening
**Rationale:** успех MVP определяется не кодом как таковым, а достижением shooter floor и общей стабильности.
**Delivers:** measured acceptance against the 20 FPS / stable-session criteria.

### Phase Ordering Rationale

- Сначала latency baseline, потом UI, потом AI path, потом adaptive logic, потом compatibility hardening.
- Такой порядок минимизирует риск потратить много времени на shell/features до доказательства feasibility.
- Это также отсекает v2 scope вроде comparison/recording до подтверждения core value.

### Research Flags

Phases likely needing deeper research during planning:
- **Phase 1:** точный выбор capture backend combinations и GPU memory movement strategy
- **Phase 3:** модель, export path и real usable internal resolution на RTX 4080M
- **Phase 5:** quirks конкретных target games

Phases with standard patterns (skip research-phase):
- **Phase 2:** launcher/session UI
- **Phase 4:** rules-based profile selection and telemetry-driven quality control

## Confidence Assessment

| Area | Confidence | Notes |
|------|------------|-------|
| Stack | MEDIUM | Official sources strong, but their combination for this exact product still needs benchmarking |
| Features | HIGH | User goals and v1 scope are already quite clear |
| Architecture | MEDIUM | Module boundaries are clear, but exact capture/inference glue must be validated experimentally |
| Pitfalls | HIGH | Domain risks are obvious and directly tied to latency/compatibility constraints |

**Overall confidence:** MEDIUM

### Gaps to Address

- Точная модель/resolution pair, которая держит target FPS на RTX 4080M
- Как именно target games behave under WGC vs DXGI fallback
- Насколько агрессивный style prompt допустим до появления temporal instability

## Sources

### Primary (HIGH confidence)
- Microsoft Learn - Windows Graphics Capture and DXGI duplication docs
- ONNX Runtime docs - TensorRT Execution Provider
- Hugging Face diffusers docs - SDXL Turbo
- NVIDIA - Video Codec SDK
- Qt docs - Qt for Python / desktop UI entry points

### Secondary (MEDIUM confidence)
- StreamDiffusion official repository - research signals for real-time img2img feasibility and streaming patterns

### Tertiary (LOW confidence)
- Combined architectural inference from official docs and user-provided performance goals

---
*Research completed: 2026-03-16*
*Ready for roadmap: yes*
