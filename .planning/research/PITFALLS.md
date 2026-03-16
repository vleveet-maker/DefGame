# Pitfalls Research

**Domain:** Real-time AI enhancement for live gameplay
**Researched:** 2026-03-16
**Confidence:** MEDIUM

## Critical Pitfalls

### Pitfall 1: CPU Round-Trips Kill the Latency Budget

**What goes wrong:**
Pipeline technically works, but frame time spikes so hard that gameplay feels sluggish or drops under the target FPS floor.

**Why it happens:**
Developers bounce textures through CPU RAM for convenience during capture, preprocess, debug overlays or postprocessing.

**How to avoid:**
Keep the hot path GPU-resident from capture through inference and presentation, and measure every synchronization point.

**Warning signs:**
- FPS collapses when AI path is enabled even at low resolution
- GPU utilization looks modest, but frame time is still high
- Turning off one CPU-side copy suddenly gives a large speedup

**Phase to address:**
Phase 1

---

### Pitfall 2: Treating All Games as the Same Workload

**What goes wrong:**
One global preset works for a slow RPG but makes shooters unplayable, or the preset tuned for shooters makes slower games look unimpressive.

**Why it happens:**
The system is designed around GPU power only and ignores pacing, camera motion and acceptable latency by game type.

**How to avoid:**
Build GPU-aware and game-aware profile layers separately, and validate them on the exact target titles.

**Warning signs:**
- Team keeps arguing about "quality vs speed" as if there is one universal answer
- Fast-motion scenes break much harder than menu/static scenes
- Per-game overrides start appearing as ad-hoc hacks

**Phase to address:**
Phase 4

---

### Pitfall 3: Choosing a Beautiful but Too Heavy Model First

**What goes wrong:**
The visuals look exciting in isolated tests, but the live session never becomes comfortably playable.

**Why it happens:**
It is emotionally tempting to start from the best-looking multi-step diffusion setup instead of the cheapest acceptable one.

**How to avoid:**
Start with one-step / low-step models and a brutally simple benchmark harness; earn heavier features only after the baseline is playable.

**Warning signs:**
- Early demos are clips, not real playable sessions
- Model loading/export work keeps growing before a stable baseline exists
- Every improvement in image quality costs disproportionate latency

**Phase to address:**
Phase 3

---

### Pitfall 4: Capture Backend Works for One Game but Not for Legacy Fullscreen Variants

**What goes wrong:**
The shell launches and works on one target game, but another title shows black frames, wrong colors or unstable timing.

**Why it happens:**
Old PC games use a mix of presentation paths; one capture API is rarely enough for all compatibility cases.

**How to avoid:**
Design capture as a pluggable backend with WGC primary and DXGI duplication fallback, and record per-game quirks explicitly.

**Warning signs:**
- One target game only works in windowed mode
- Fullscreen behavior differs radically between titles
- Fixes for one game break another

**Phase to address:**
Phase 5

---

### Pitfall 5: Temporal Flicker Makes the "Remaster" Look Worse Than the Original

**What goes wrong:**
Single frames look great, but in motion the image shimmers, changes style too aggressively or feels unstable.

**Why it happens:**
Prompt strength and model behavior are tuned per-frame without enough temporal constraints or stabilization.

**How to avoid:**
Treat stabilization as a first-class stage and keep v1 prompt/style ambitions modest until baseline coherence is measured.

**Warning signs:**
- Screenshots look better than live gameplay
- UI elements and edges change character frame to frame
- Users lower prompt strength manually to reduce chaos

**Phase to address:**
Phase 6

## Technical Debt Patterns

| Shortcut | Immediate Benefit | Long-term Cost | When Acceptable |
|----------|-------------------|----------------|-----------------|
| Hardcoded per-game hacks in random files | Быстро чинит один кейс | Support matrix превращается в хаос | Только как временный patch с обязательным переносом в profile system |
| One giant session class | Быстро собрать MVP | Capture, pipeline, present и telemetry спутываются | Допустимо только на throwaway spike |
| Recording logic inside hot path | Проще быстро "подцепить" запись | Съедает latency и усложняет весь runtime | Не для MVP |

## Integration Gotchas

| Integration | Common Mistake | Correct Approach |
|-------------|----------------|------------------|
| Capture APIs | Предположить, что один backend покроет все target games | Держать primary + fallback backends и явный compatibility log |
| TensorRT / ORT | Экспортировать модель слишком поздно и обнаружить operator gaps в конце | Проверить export/inference path на spike-фазе до большого UI effort |
| Prompt-driven enhancement | Считать prompt чисто cosmetic input | Ограничить его влияния preset rules и latency-safe defaults |

## Performance Traps

| Trap | Symptoms | Prevention | When It Breaks |
|------|----------|------------|----------------|
| Per-frame allocations | Нестабильный frametime, micro-stutters | Reuse buffers and engine resources | Практически сразу на live path |
| Dynamic engine rebuilds | Долгие pauses при смене resolution/profile | Ограничить число preset shapes и кэшировать engines | Как только появляются several quality tiers |
| Overly large internal resolution | Картинка красивая, но latency budget рушится | Начать с conservative internal resolutions и поднимать их только по benchmark result | На fast-motion games |

## Security Mistakes

| Mistake | Risk | Prevention |
|---------|------|------------|
| Запуск arbitrary executable without validation | Пользователь легко сломает session setup | Явно хранить game entries и показывать выбранный path |
| Писать временные frame dumps в неожиданные места | Лишний I/O и утечки данных/диска | По умолчанию не писать кадры на диск в live mode |

## UX Pitfalls

| Pitfall | User Impact | Better Approach |
|---------|-------------|-----------------|
| Скрытая деградация качества без объяснения | Пользователь не понимает, почему картинка "стала хуже" | Показывать активный preset и reason for fallback |
| Prompt field without sane defaults | Пользователь не знает, что писать | Дать placeholder/examples и safe default |
| No visible FPS/latency feedback | Нельзя судить, успех это или нет | Показывать telemetry panel в debug/dev режиме |

## "Looks Done But Isn't" Checklist

- [ ] **Capture path:** работает не только в тестовом окне, но и в реальных target games
- [ ] **AI path:** main-screen output не ломается при длительной сессии
- [ ] **Adaptive quality:** preset rules проверены не только на одной игре
- [ ] **Prompt support:** свободный prompt не делает изображение хаотичным по умолчанию
- [ ] **Performance target:** shooter-like case удерживает >=20 FPS, а не только average over short clip

## Recovery Strategies

| Pitfall | Recovery Cost | Recovery Steps |
|---------|---------------|----------------|
| CPU round-trips | MEDIUM | Profile copies, move preprocessing back to GPU, simplify overlay path |
| Heavy model choice | MEDIUM | Drop to one-step model, lower internal resolution, re-benchmark |
| Per-game capture failures | HIGH | Isolate backend issue, add explicit profile/backend override, update support matrix |
| Temporal flicker | MEDIUM | Lower prompt strength, add stabilization, reduce aggressive style transforms |

## Pitfall-to-Phase Mapping

| Pitfall | Prevention Phase | Verification |
|---------|------------------|--------------|
| CPU round-trips | Phase 1 | End-to-end capture/present telemetry proves stable frametime baseline |
| Heavy model choice | Phase 3 | One-step AI path reaches playable baseline before polish work starts |
| One preset for all games | Phase 4 | Different profiles exist for shooter vs slow game classes |
| Capture backend mismatch | Phase 5 | At least 2-3 target games launch/capture/present stably |
| Temporal flicker | Phase 6 | Long-session validation shows coherent output, not just nice screenshots |

## Sources

- Microsoft capture API documentation
- ONNX Runtime / TensorRT provider documentation
- Hugging Face diffusion model docs
- StreamDiffusion official repository
- User-provided hardware, target games, and performance expectations

---
*Pitfalls research for: real-time AI enhancement for live gameplay*
*Researched: 2026-03-16*
