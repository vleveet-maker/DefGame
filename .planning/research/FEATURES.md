# Feature Research

**Domain:** Real-time AI enhancement shell for old PC games
**Researched:** 2026-03-16
**Confidence:** MEDIUM

## Feature Landscape

### Table Stakes (Users Expect These)

| Feature | Why Expected | Complexity | Notes |
|---------|--------------|------------|-------|
| Controlled game launch / attach flow | Пользователь должен понимать, что именно DefGame обрабатывает | MEDIUM | Для MVP достаточно launch-first сценария вместо универсального attach-to-anything |
| Real-time enhanced output | Без live output продукт превращается в офлайновый видео-фильтр, а не игровую оболочку | HIGH | Это главный proof point проекта |
| Quality preset selection | Разные железо и игры требуют разный budget | MEDIUM | В MVP достаточно нескольких profile tiers вместо "магического AI" |
| Performance telemetry | Иначе невозможно понять, играбелен ли pipeline | MEDIUM | FPS, frame time и режим fallback должны быть видимыми |
| Safe fallback / bypass | Игровая сессия не должна умирать из-за тяжелого профиля | MEDIUM | Нужен light mode или bypass path вместо hard crash |

### Differentiators (Competitive Advantage)

| Feature | Value Proposition | Complexity | Notes |
|---------|-------------------|------------|-------|
| Free-form style prompt before launch | Дает ощущение "нейросетевого ремастера под настроение" без тяжелого editor UI | LOW | Хорошо совпадает с личным use case |
| Genre-aware adaptive quality | Медленные RPG/стратегии и быстрые шутеры могут жить на разных preset budgets | MEDIUM | Это сильнее differentiates продукт, чем просто slider качества |
| Temporal stabilization | Уменьшает flicker и делает enhancement более похожим на coherent remaster | HIGH | Лучше добавлять после базовой playable версии |
| Per-game profile tuning | Для legacy titles profile-level hacks часто полезнее универсальной магии | MEDIUM | Особенно важно для TimeShift vs Heroes IV |

### Anti-Features (Commonly Requested, Often Problematic)

| Feature | Why Requested | Why Problematic | Alternative |
|---------|---------------|-----------------|-------------|
| "Поддерживать все старые игры сразу" | Кажется естественным ожиданием для оболочки | Сильно раздувает capture/API compatibility scope и ломает MVP | Ограничить v1 списком из 2-4 целевых игр |
| Heavy cinematic multi-step diffusion | Хочется максимального визуального вау-эффекта | Легко убивает latency и FPS | Начать с one-step / low-step path |
| Recording/comparison in v1 critical path | Хочется сразу делать красивые демонстрации | Уводит effort из playable runtime в media tooling | Отложить во v1.x / v2 |

## Feature Dependencies

```text
[Real-time enhanced output]
    `--requires--> [Capture/present loop]
                       `--requires--> [Telemetry]

[Adaptive quality]
    `--requires--> [Telemetry]
    `--requires--> [Game/GPU profiles]

[Second monitor compare]
    `--requires--> [Stable main-screen output]

[Recording]
    `--requires--> [Stable main-screen output]
    `--enhances--> [Comparison mode]
```

### Dependency Notes

- **Adaptive quality requires telemetry:** без измерения FPS/latency невозможно корректно переключать presets.
- **Recording depends on stable main-screen output:** сначала нужно доказать playable live path, потом записывать его.
- **Comparison mode depends on stable main-screen output:** второй монитор не имеет смысла, если базовый output еще нестабилен.

## MVP Definition

### Launch With (v1)

- [ ] Запуск выбранной игры через DefGame - без этого нет управляемой сессии
- [ ] Main-screen AI output - это и есть core value продукта
- [ ] Free-form style prompt before launch - дешево по сложности, но сильно влияет на ценность
- [ ] GPU/game-aware quality presets - это напрямую связано с playable latency
- [ ] FPS/latency telemetry + fallback path - без этого нельзя валидировать успех MVP
- [ ] Stable support for 2-3 target games - это формальный критерий успеха первой версии

### Add After Validation (v1.x)

- [ ] Temporal stabilization improvements - добавлять после доказательства baseline latency
- [ ] Saved per-game tuning presets - полезно, когда уже понятно, какие игры реально остаются в support matrix
- [ ] Better prompt guidance / prompt presets - когда базовый flow уже рабочий

### Future Consideration (v2+)

- [ ] Second-monitor comparison mode - полезно для демонстраций и оценки качества
- [ ] Side-by-side recording/export - нужно для sharable comparisons
- [ ] AMD / vendor-neutral support - отдельный продуктовый шаг

## Feature Prioritization Matrix

| Feature | User Value | Implementation Cost | Priority |
|---------|------------|---------------------|----------|
| Main-screen AI output | HIGH | HIGH | P1 |
| Game launch shell | HIGH | MEDIUM | P1 |
| GPU/game quality presets | HIGH | MEDIUM | P1 |
| Telemetry + fallback | HIGH | MEDIUM | P1 |
| Temporal stabilization | MEDIUM | HIGH | P2 |
| Saved per-game presets | MEDIUM | MEDIUM | P2 |
| Second monitor compare | MEDIUM | MEDIUM | P3 |
| Recording | MEDIUM | MEDIUM | P3 |

**Priority key:**
- P1: Must have for launch
- P2: Should have, add when possible
- P3: Nice to have, future consideration

## Competitor Feature Analysis

| Feature | Competitor A | Competitor B | Our Approach |
|---------|--------------|--------------|--------------|
| Upscaling/frame enhancement | Existing tools often stop at scaling/frame-gen | Streaming diffusion demos focus on generation, not game shell UX | Combine shell UX with low-step enhancement tuned for old games |
| Comparison/recording | Often externalized into OBS/manual workflows | Rarely integrated into gameplay-first tools | Defer until core playable path is proven |

## Sources

- Official platform and runtime docs from Microsoft, ONNX Runtime, NVIDIA, Hugging Face
- StreamDiffusion official repository for real-time img2img prototype signals
- User-provided target games and success criteria for MVP prioritization

---
*Feature research for: real-time AI enhancement shell for old PC games*
*Researched: 2026-03-16*
