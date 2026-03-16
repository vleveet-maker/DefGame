# Stack Research

**Domain:** Windows-first real-time game frame enhancement wrapper for old PC games
**Researched:** 2026-03-16
**Confidence:** MEDIUM

## Recommended Stack

### Core Technologies

| Technology | Version | Purpose | Why Recommended |
|------------|---------|---------|-----------------|
| C++ / MSVC | C++20 | Нативный shell, capture/present loop, low-latency control path | Для Windows-first real-time пайплайна проще держать hot path рядом с Direct3D и не упираться в Python overhead в каждом кадре |
| Direct3D + Windows Graphics Capture | D3D11/D3D12, Win10+ | Захват окна/экрана и GPU-resident передача кадров | Microsoft документирует `Windows.Graphics.Capture` как capture API для display/app frames и desktop apps |
| DXGI Desktop Duplication fallback | DXGI 1.5+ | Запасной capture backend для сложных fullscreen/legacy случаев | `IDXGIOutput5::DuplicateOutput1` позволяет получать original back-buffer format и явно оптимизирован для desktop duplication/fullscreen surfaces |
| ONNX Runtime + TensorRT Execution Provider | ORT 1.x + TensorRT 10.x family | Реальный inference runtime на NVIDIA | Это дает более реалистичный deployment path для Windows desktop app, чем держать весь production pipeline на чистом PyTorch |
| One-step diffusion model family | SDXL Turbo / SD-Turbo class | Базовая image-to-image enhancement модель для MVP | Hugging Face описывает SDXL Turbo как модель, способную работать за 1 step; это лучше совпадает с latency budget, чем тяжелые multi-step pipelines |

### Supporting Libraries

| Library | Version | Purpose | When to Use |
|---------|---------|---------|-------------|
| Qt 6 Widgets / PySide6 | 6.x | Быстрый launcher UI для выбора игры, GPU и prompt | Подходит для оболочки, где UI важен, но не должен мешать горячему GPU-пути |
| StreamDiffusion | current mainline prototype tool | Быстрый R&D стенд для проверки streaming img2img идеи | Использовать на раннем spike-этапе для проверки latency/quality trade-offs до полной production-интеграции |
| NVIDIA Video Codec SDK | current | Будущий путь для записи/сравнительных видео через NVENC | Нужен не для MVP, а для сравнения и recording после валидации core pipeline |
| Windows ML | current | Вариант для будущего vendor-neutral path | Microsoft позиционирует Windows ML как путь вперед для on-device inference; полезно держать в голове для AMD/non-NVIDIA версии |

### Development Tools

| Tool | Purpose | Notes |
|------|---------|-------|
| CMake | Сборка нативного runtime и модульной структуры | Удобен для раздельных capture/pipeline/presentation модулей |
| vcpkg | Управление C++ зависимостями на Windows | Упростит Qt / ONNX Runtime / вспомогательные библиотеки |
| Python 3.10+ | Быстрые эксперименты с моделями и preprocessing | Использовать для R&D и export-to-ONNX, не обязательно как production hot path |

## Installation

```bash
# Core idea (native path)
# C++20 + CMake + Direct3D + ONNX Runtime/TensorRT

# Prototype idea (research spike)
# Python 3.10+ + diffusers/streamdiffusion + model export to ONNX/TensorRT
```

## Alternatives Considered

| Recommended | Alternative | When to Use Alternative |
|-------------|-------------|-------------------------|
| Windows Graphics Capture | Desktop Duplication only | Если целевые игры стабильно ведут себя как legacy fullscreen и WGC дает меньше совместимости |
| ONNX Runtime + TensorRT EP | Pure PyTorch + diffusers | На раннем research spike, когда важнее скорость экспериментов, чем production deployment |
| NVIDIA-first runtime | Windows ML / DirectML path | Когда проект выйдет за пределы личного RTX-only use case |
| Native C++ hot path | Pure Python shell | Только если spike докажет, что latency budget уверенно держится и Python действительно не становится bottleneck |

## What NOT to Use

| Avoid | Why | Use Instead |
|-------|-----|-------------|
| CPU readback между каждым этапом пайплайна | Это почти гарантированно съест latency budget | Держать кадр на GPU от capture до present |
| Тяжелый multi-step video diffusion как базовый MVP path | Для live gameplay это слишком дорогой baseline | Начать с one-step / low-step img2img pipeline |
| Vendor-neutral abstraction с первого дня | Добавляет слишком много неизвестных для личного MVP | NVIDIA-first implementation под RTX 4080M |
| Ставить recording/comparison в core path MVP | Сложность вырастет быстрее, чем value | Сначала доказать main-screen enhancement и playable latency |

## Stack Patterns by Variant

**If the goal is fastest possible validation:**
- Use Python + StreamDiffusion as a research harness
- Because it lets us quickly benchmark prompt/model/resolution ideas before hardening the runtime

**If the goal is stable playable MVP on Windows:**
- Use native capture/presentation with ORT/TensorRT-backed inference
- Because the hot path must control memory movement and latency very tightly

**If future AMD support becomes important:**
- Revisit Windows ML / vendor-neutral ONNX deployment
- Because NVIDIA-specific optimizations should not be allowed to leak everywhere in the architecture

## Version Compatibility

| Package A | Compatible With | Notes |
|-----------|-----------------|-------|
| ONNX Runtime 1.x | TensorRT 10.x family | Точные minor versions нужно сверить перед implementation phase |
| Qt 6.x / PySide6 | Windows 11 / Windows 10 modern desktop | Для launcher-level UI этого достаточно |
| SDXL Turbo class models | One-step img2img experimentation | Документация указывает на 1-step path; реальные acceptable resolutions нужно валидировать в benchmarks |

## Sources

- Microsoft Learn: Windows Graphics Capture namespace - https://learn.microsoft.com/en-us/uwp/api/windows.graphics.capture?view=winrt-26100
- Microsoft Learn: IDXGIOutput5::DuplicateOutput1 - https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_5/nf-dxgi1_5-idxgioutput5-duplicateoutput1
- ONNX Runtime docs: TensorRT Execution Provider - https://onnxruntime.ai/docs/execution-providers/TensorRT-ExecutionProvider.html
- Hugging Face diffusers docs: SDXL Turbo - https://huggingface.co/docs/diffusers/en/using-diffusers/sdxl_turbo
- StreamDiffusion official repository - https://github.com/cumulo-autumn/StreamDiffusion
- Qt for Python docs - https://doc.qt.io/qtforpython-6/gettingstarted.html
- Microsoft Learn: Windows ML overview - https://learn.microsoft.com/en-us/windows/ai/windows-ml/overview
- NVIDIA Video Codec SDK - https://developer.nvidia.com/video-codec-sdk

---
*Stack research for: Windows-first real-time game frame enhancement wrapper*
*Researched: 2026-03-16*
