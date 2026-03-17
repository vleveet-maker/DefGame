# Roadmap: DefGame

## Overview

DefGame starts as a latency-first MVP: сначала мы доказываем, что можем захватывать и переотображать старую игру с измеряемым frame budget, потом добавляем one-step AI enhancement, затем делаем quality adaptation по GPU и типу игры, и только после этого закрываем совместимость и acceptance criteria на выбранных тайтлах.

## Phases

**Phase Numbering:**
- Integer phases (1, 2, 3): Planned milestone work
- Decimal phases (2.1, 2.2): Urgent insertions (marked with INSERTED)

Decimal phases appear between their surrounding integers in numeric order.

- [x] **Phase 1: Baseline Capture** - Собрать baseline capture/present loop и telemetry без тяжелой AI-магии (completed 2026-03-16)
- [x] **Phase 2: Session Shell** - Добавить launcher flow с выбором игры, GPU и style prompt (completed 2026-03-17)
- [x] **Phase 3: AI Main Path** - Подключить one-step enhancement и выводить результат на основной экран (completed 2026-03-17)
- [x] **Phase 4: Adaptive Profiles** - Научить систему менять quality по GPU и типу игры (completed 2026-03-17)
- [ ] **Phase 5: Game Compatibility** - Довести выбранные target games до стабильных игровых сессий
- [ ] **Phase 6: V1 Acceptance** - Подтвердить shooter floor, стабильность и личную пригодность MVP

## Phase Details

### Phase 1: Baseline Capture
**Goal**: Получить стабильный capture/present runtime с измеримыми FPS и latency метриками
**Depends on**: Nothing (first phase)
**Requirements**: [PIPE-01, ADAPT-03]
**Success Criteria** (what must be TRUE):
  1. DefGame может захватывать и показывать видеопоток целевой игры или тестового окна в реальном времени
  2. Пользователь видит FPS и latency метрики, достаточные для оценки playability
  3. Базовый runtime работает без обязательной AI-обработки и служит контрольной точкой для дальнейших фаз
**Plans**: 2 plans

Plans:
- [x] 01-01-PLAN.md - Build the native capture backend selector and flip-model baseline viewer
- [x] 01-02-PLAN.md - Add frame metrics, visible telemetry, and a benchmark JSON harness

### Phase 2: Session Shell
**Goal**: Дать пользователю управляемый session flow перед запуском игры
**Depends on**: Phase 1
**Requirements**: [SESS-01, SESS-02, SESS-03]
**Success Criteria** (what must be TRUE):
  1. Пользователь может выбрать игру из конфигурации DefGame и запустить ее через оболочку
  2. Перед стартом пользователь может выбрать GPU/profile tier
  3. Перед стартом пользователь может ввести короткий свободный style prompt
**Plans**: 2 plans

Plans:
- [x] 02-01: Сделать launcher/session UI
- [x] 02-02: Подключить session orchestration и profile loading

### Phase 3: AI Main Path
**Goal**: Подключить легкий AI enhancement path и безопасный fallback для main-screen output
**Depends on**: Phase 2
**Requirements**: [PIPE-02, PIPE-03]
**Success Criteria** (what must be TRUE):
  1. AI-enhanced изображение выводится на основной экран в реальном времени
  2. Система может переключиться на более легкий preset или bypass вместо падения
  3. Пользователь может сравнить baseline и AI path по telemetry, не выходя за рамки рабочего session flow
**Plans**: 2 plans

Plans:
- [x] 03-01: Интегрировать one-step inference path
- [x] 03-02: Добавить fallback/degradation behavior

### Phase 4: Adaptive Profiles
**Goal**: Автоматизировать выбор quality режима по GPU и характеру игры
**Depends on**: Phase 3
**Requirements**: [ADAPT-01, ADAPT-02]
**Success Criteria** (what must be TRUE):
  1. DefGame выбирает разные quality presets для разных GPU capability tiers
  2. DefGame умеет различать хотя бы быстрый и медленный игровые классы при выборе processing budget
  3. Пользователь может переопределить автоматический выбор, если хочет более быстрый или более красивый режим
**Plans**: 2 plans

Plans:
- [x] 04-01: Реализовать capability/profile resolver
- [x] 04-02: Связать adaptive rules с runtime telemetry

### Phase 5: Game Compatibility
**Goal**: Закрыть совместимость и стабильность на целевых играх MVP
**Depends on**: Phase 4
**Requirements**: [COMP-01]
**Success Criteria** (what must be TRUE):
  1. Как минимум 2-3 игры из целевого списка проходят launch/capture/present cycle без критических срывов
  2. Для поддерживаемых игр определены working presets и documented quirks
  3. Поддержка не основана на ручном "магическом" запуске - flow повторяем
**Plans**: TBD

Plans:
- [ ] 05-01: Проверить и стабилизировать target games
- [ ] 05-02: Описать support matrix и game-specific quirks

### Phase 6: V1 Acceptance
**Goal**: Подтвердить, что MVP действительно играбелен и ценен на личном железе пользователя
**Depends on**: Phase 5
**Requirements**: [COMP-02]
**Success Criteria** (what must be TRUE):
  1. Shooter-like target session удерживает не меньше 20 FPS на RTX 4080M profile
  2. Медленные игры могут использовать более качественный preset без разрушения session stability
  3. Пользователь может честно сказать, что DefGame уже полезен как личный tool для старых игр
**Plans**: TBD

Plans:
- [ ] 06-01: Провести acceptance benchmarks и tuning
- [ ] 06-02: Довести v1 polishing issues, найденные в playtests

## Progress

**Execution Order:**
Phases execute in numeric order: 1 -> 2 -> 3 -> 4 -> 5 -> 6

| Phase | Plans Complete | Status | Completed |
|-------|----------------|--------|-----------|
| 1. Baseline Capture | 2/2 | Complete   | 2026-03-16 |
| 2. Session Shell | 2/2 | Complete | 2026-03-17 |
| 3. AI Main Path | 2/2 | Complete | 2026-03-17 |
| 4. Adaptive Profiles | 2/2 | Complete | 2026-03-17 |
| 5. Game Compatibility | 0/2 | Not started | - |
| 6. V1 Acceptance | 0/2 | Not started | - |
