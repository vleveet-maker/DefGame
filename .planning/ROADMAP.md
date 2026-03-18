# Roadmap: DefGame

## Overview

DefGame starts as a latency-first MVP: СЃРЅР°С‡Р°Р»Р° РјС‹ РґРѕРєР°Р·С‹РІР°РµРј, С‡С‚Рѕ РјРѕР¶РµРј Р·Р°С…РІР°С‚С‹РІР°С‚СЊ Рё РїРµСЂРµРѕС‚РѕР±СЂР°Р¶Р°С‚СЊ СЃС‚Р°СЂСѓСЋ РёРіСЂСѓ СЃ РёР·РјРµСЂСЏРµРјС‹Рј frame budget, РїРѕС‚РѕРј РґРѕР±Р°РІР»СЏРµРј one-step AI enhancement, Р·Р°С‚РµРј РґРµР»Р°РµРј quality adaptation РїРѕ GPU Рё С‚РёРїСѓ РёРіСЂС‹, Рё С‚РѕР»СЊРєРѕ РїРѕСЃР»Рµ СЌС‚РѕРіРѕ Р·Р°РєСЂС‹РІР°РµРј СЃРѕРІРјРµСЃС‚РёРјРѕСЃС‚СЊ Рё acceptance criteria РЅР° РІС‹Р±СЂР°РЅРЅС‹С… С‚Р°Р№С‚Р»Р°С….

## Phases

**Phase Numbering:**
- Integer phases (1, 2, 3): Planned milestone work
- Decimal phases (2.1, 2.2): Urgent insertions (marked with INSERTED)

Decimal phases appear between their surrounding integers in numeric order.

- [x] **Phase 1: Baseline Capture** - РЎРѕР±СЂР°С‚СЊ baseline capture/present loop Рё telemetry Р±РµР· С‚СЏР¶РµР»РѕР№ AI-РјР°РіРёРё (completed 2026-03-16)
- [x] **Phase 2: Session Shell** - Р”РѕР±Р°РІРёС‚СЊ launcher flow СЃ РІС‹Р±РѕСЂРѕРј РёРіСЂС‹, GPU Рё style prompt (completed 2026-03-17)
- [x] **Phase 3: AI Main Path** - РџРѕРґРєР»СЋС‡РёС‚СЊ one-step enhancement Рё РІС‹РІРѕРґРёС‚СЊ СЂРµР·СѓР»СЊС‚Р°С‚ РЅР° РѕСЃРЅРѕРІРЅРѕР№ СЌРєСЂР°РЅ (completed 2026-03-17)
- [x] **Phase 4: Adaptive Profiles** - РќР°СѓС‡РёС‚СЊ СЃРёСЃС‚РµРјСѓ РјРµРЅСЏС‚СЊ quality РїРѕ GPU Рё С‚РёРїСѓ РёРіСЂС‹ (completed 2026-03-17)
- [ ] **Phase 5: Game Compatibility** - Р”РѕРІРµСЃС‚Рё РІС‹Р±СЂР°РЅРЅС‹Рµ target games РґРѕ СЃС‚Р°Р±РёР»СЊРЅС‹С… РёРіСЂРѕРІС‹С… СЃРµСЃСЃРёР№
- [ ] **Phase 6: V1 Acceptance** - РџРѕРґС‚РІРµСЂРґРёС‚СЊ shooter floor, СЃС‚Р°Р±РёР»СЊРЅРѕСЃС‚СЊ Рё Р»РёС‡РЅСѓСЋ РїСЂРёРіРѕРґРЅРѕСЃС‚СЊ MVP

## Phase Details

### Phase 1: Baseline Capture
**Goal**: РџРѕР»СѓС‡РёС‚СЊ СЃС‚Р°Р±РёР»СЊРЅС‹Р№ capture/present runtime СЃ РёР·РјРµСЂРёРјС‹РјРё FPS Рё latency РјРµС‚СЂРёРєР°РјРё
**Depends on**: Nothing (first phase)
**Requirements**: [PIPE-01, ADAPT-03]
**Success Criteria** (what must be TRUE):
  1. DefGame РјРѕР¶РµС‚ Р·Р°С…РІР°С‚С‹РІР°С‚СЊ Рё РїРѕРєР°Р·С‹РІР°С‚СЊ РІРёРґРµРѕРїРѕС‚РѕРє С†РµР»РµРІРѕР№ РёРіСЂС‹ РёР»Рё С‚РµСЃС‚РѕРІРѕРіРѕ РѕРєРЅР° РІ СЂРµР°Р»СЊРЅРѕРј РІСЂРµРјРµРЅРё
  2. РџРѕР»СЊР·РѕРІР°С‚РµР»СЊ РІРёРґРёС‚ FPS Рё latency РјРµС‚СЂРёРєРё, РґРѕСЃС‚Р°С‚РѕС‡РЅС‹Рµ РґР»СЏ РѕС†РµРЅРєРё playability
  3. Р‘Р°Р·РѕРІС‹Р№ runtime СЂР°Р±РѕС‚Р°РµС‚ Р±РµР· РѕР±СЏР·Р°С‚РµР»СЊРЅРѕР№ AI-РѕР±СЂР°Р±РѕС‚РєРё Рё СЃР»СѓР¶РёС‚ РєРѕРЅС‚СЂРѕР»СЊРЅРѕР№ С‚РѕС‡РєРѕР№ РґР»СЏ РґР°Р»СЊРЅРµР№С€РёС… С„Р°Р·
**Plans**: 2 plans

Plans:
- [x] 01-01-PLAN.md - Build the native capture backend selector and flip-model baseline viewer
- [x] 01-02-PLAN.md - Add frame metrics, visible telemetry, and a benchmark JSON harness

### Phase 2: Session Shell
**Goal**: Р”Р°С‚СЊ РїРѕР»СЊР·РѕРІР°С‚РµР»СЋ СѓРїСЂР°РІР»СЏРµРјС‹Р№ session flow РїРµСЂРµРґ Р·Р°РїСѓСЃРєРѕРј РёРіСЂС‹
**Depends on**: Phase 1
**Requirements**: [SESS-01, SESS-02, SESS-03]
**Success Criteria** (what must be TRUE):
  1. РџРѕР»СЊР·РѕРІР°С‚РµР»СЊ РјРѕР¶РµС‚ РІС‹Р±СЂР°С‚СЊ РёРіСЂСѓ РёР· РєРѕРЅС„РёРіСѓСЂР°С†РёРё DefGame Рё Р·Р°РїСѓСЃС‚РёС‚СЊ РµРµ С‡РµСЂРµР· РѕР±РѕР»РѕС‡РєСѓ
  2. РџРµСЂРµРґ СЃС‚Р°СЂС‚РѕРј РїРѕР»СЊР·РѕРІР°С‚РµР»СЊ РјРѕР¶РµС‚ РІС‹Р±СЂР°С‚СЊ GPU/profile tier
  3. РџРµСЂРµРґ СЃС‚Р°СЂС‚РѕРј РїРѕР»СЊР·РѕРІР°С‚РµР»СЊ РјРѕР¶РµС‚ РІРІРµСЃС‚Рё РєРѕСЂРѕС‚РєРёР№ СЃРІРѕР±РѕРґРЅС‹Р№ style prompt
**Plans**: 2 plans

Plans:
- [x] 02-01: РЎРґРµР»Р°С‚СЊ launcher/session UI
- [x] 02-02: РџРѕРґРєР»СЋС‡РёС‚СЊ session orchestration Рё profile loading

### Phase 3: AI Main Path
**Goal**: РџРѕРґРєР»СЋС‡РёС‚СЊ Р»РµРіРєРёР№ AI enhancement path Рё Р±РµР·РѕРїР°СЃРЅС‹Р№ fallback РґР»СЏ main-screen output
**Depends on**: Phase 2
**Requirements**: [PIPE-02, PIPE-03]
**Success Criteria** (what must be TRUE):
  1. AI-enhanced РёР·РѕР±СЂР°Р¶РµРЅРёРµ РІС‹РІРѕРґРёС‚СЃСЏ РЅР° РѕСЃРЅРѕРІРЅРѕР№ СЌРєСЂР°РЅ РІ СЂРµР°Р»СЊРЅРѕРј РІСЂРµРјРµРЅРё
  2. РЎРёСЃС‚РµРјР° РјРѕР¶РµС‚ РїРµСЂРµРєР»СЋС‡РёС‚СЊСЃСЏ РЅР° Р±РѕР»РµРµ Р»РµРіРєРёР№ preset РёР»Рё bypass РІРјРµСЃС‚Рѕ РїР°РґРµРЅРёСЏ
  3. РџРѕР»СЊР·РѕРІР°С‚РµР»СЊ РјРѕР¶РµС‚ СЃСЂР°РІРЅРёС‚СЊ baseline Рё AI path РїРѕ telemetry, РЅРµ РІС‹С…РѕРґСЏ Р·Р° СЂР°РјРєРё СЂР°Р±РѕС‡РµРіРѕ session flow
**Plans**: 2 plans

Plans:
- [x] 03-01: РРЅС‚РµРіСЂРёСЂРѕРІР°С‚СЊ one-step inference path
- [x] 03-02: Р”РѕР±Р°РІРёС‚СЊ fallback/degradation behavior

### Phase 4: Adaptive Profiles
**Goal**: РђРІС‚РѕРјР°С‚РёР·РёСЂРѕРІР°С‚СЊ РІС‹Р±РѕСЂ quality СЂРµР¶РёРјР° РїРѕ GPU Рё С…Р°СЂР°РєС‚РµСЂСѓ РёРіСЂС‹
**Depends on**: Phase 3
**Requirements**: [ADAPT-01, ADAPT-02]
**Success Criteria** (what must be TRUE):
  1. DefGame РІС‹Р±РёСЂР°РµС‚ СЂР°Р·РЅС‹Рµ quality presets РґР»СЏ СЂР°Р·РЅС‹С… GPU capability tiers
  2. DefGame СѓРјРµРµС‚ СЂР°Р·Р»РёС‡Р°С‚СЊ С…РѕС‚СЏ Р±С‹ Р±С‹СЃС‚СЂС‹Р№ Рё РјРµРґР»РµРЅРЅС‹Р№ РёРіСЂРѕРІС‹Рµ РєР»Р°СЃСЃС‹ РїСЂРё РІС‹Р±РѕСЂРµ processing budget
  3. РџРѕР»СЊР·РѕРІР°С‚РµР»СЊ РјРѕР¶РµС‚ РїРµСЂРµРѕРїСЂРµРґРµР»РёС‚СЊ Р°РІС‚РѕРјР°С‚РёС‡РµСЃРєРёР№ РІС‹Р±РѕСЂ, РµСЃР»Рё С…РѕС‡РµС‚ Р±РѕР»РµРµ Р±С‹СЃС‚СЂС‹Р№ РёР»Рё Р±РѕР»РµРµ РєСЂР°СЃРёРІС‹Р№ СЂРµР¶РёРј
**Plans**: 2 plans

Plans:
- [x] 04-01: Р РµР°Р»РёР·РѕРІР°С‚СЊ capability/profile resolver
- [x] 04-02: РЎРІСЏР·Р°С‚СЊ adaptive rules СЃ runtime telemetry

### Phase 5: Game Compatibility
**Goal**: Р—Р°РєСЂС‹С‚СЊ СЃРѕРІРјРµСЃС‚РёРјРѕСЃС‚СЊ Рё СЃС‚Р°Р±РёР»СЊРЅРѕСЃС‚СЊ РЅР° С†РµР»РµРІС‹С… РёРіСЂР°С… MVP
**Depends on**: Phase 4
**Requirements**: [COMP-01]
**Success Criteria** (what must be TRUE):
  1. РљР°Рє РјРёРЅРёРјСѓРј 2-3 РёРіСЂС‹ РёР· С†РµР»РµРІРѕРіРѕ СЃРїРёСЃРєР° РїСЂРѕС…РѕРґСЏС‚ launch/capture/present cycle Р±РµР· РєСЂРёС‚РёС‡РµСЃРєРёС… СЃСЂС‹РІРѕРІ
  2. Р”Р»СЏ РїРѕРґРґРµСЂР¶РёРІР°РµРјС‹С… РёРіСЂ РѕРїСЂРµРґРµР»РµРЅС‹ working presets Рё documented quirks
  3. РџРѕРґРґРµСЂР¶РєР° РЅРµ РѕСЃРЅРѕРІР°РЅР° РЅР° СЂСѓС‡РЅРѕРј "РјР°РіРёС‡РµСЃРєРѕРј" Р·Р°РїСѓСЃРєРµ - flow РїРѕРІС‚РѕСЂСЏРµРј
**Plans**: 2 plans

Plans:
- [x] 05-01: Проверить и стабилизировать target games
- [x] 05-02: Описать support matrix и game-specific quirks

### Phase 05.1: Game Window Capture for Same-Screen Compare (INSERTED)

**Goal**: Make same-screen compare capture the launched game window instead of the whole desktop
**Requirements**: [COMP-01]
**Depends on:** Phase 5
**Success Criteria** (what must be TRUE):
  1. Same-screen compare targets the launched game window instead of duplicating the full monitor output
  2. Session and report artifacts persist `capture_source=game-window` and `capture_target_pid` truthfully
  3. `Heroes IV` can be retested on one monitor without self-capture ambiguity
**Plans:** 1 plans

Plans:
- [x] 05.1-01: Add game-window capture by PID/HWND and same-screen compare smoke coverage

### Phase 05.1.1: Real Accelerator Backend for Ultra9 and RTX 4080M (INSERTED)

**Goal:** Replace the current Ultra9 diagnostic filter with a real accelerator-backed enhancement path while preserving the later RTX 4080M route
**Requirements**: [PIPE-02, COMP-01]
**Depends on:** Phase 5.1
**Success Criteria** (what must be TRUE):
  1. On the current Ultra9 machine, the active `Heroes IV` lane uses a real accelerator-backed backend or reports a truthful fallback instead of silently staying on the diagnostic remaster filter
  2. Launcher, runtime, benchmark, and compatibility evidence all expose `backend_kind`, `accelerator_device`, and prompt behavior truthfully
  3. The later RTX 4080M path remains aligned with TensorRT rather than being thrown away while fixing the Ultra9 lane
**Plans:** 2/2 plans complete

Plans:
- [x] 05.1.1-01: Externalize backend policy and truthful accelerator reporting
- [x] 05.1.1-02: Integrate the first real Ultra9 backend while preserving RTX continuity

### Phase 6: V1 Acceptance
**Goal**: РџРѕРґС‚РІРµСЂРґРёС‚СЊ, С‡С‚Рѕ MVP РґРµР№СЃС‚РІРёС‚РµР»СЊРЅРѕ РёРіСЂР°Р±РµР»РµРЅ Рё С†РµРЅРµРЅ РЅР° Р»РёС‡РЅРѕРј Р¶РµР»РµР·Рµ РїРѕР»СЊР·РѕРІР°С‚РµР»СЏ
**Depends on**: Phase 5
**Requirements**: [COMP-02]
**Success Criteria** (what must be TRUE):
  1. Shooter-like target session СѓРґРµСЂР¶РёРІР°РµС‚ РЅРµ РјРµРЅСЊС€Рµ 20 FPS РЅР° RTX 4080M profile
  2. РњРµРґР»РµРЅРЅС‹Рµ РёРіСЂС‹ РјРѕРіСѓС‚ РёСЃРїРѕР»СЊР·РѕРІР°С‚СЊ Р±РѕР»РµРµ РєР°С‡РµСЃС‚РІРµРЅРЅС‹Р№ preset Р±РµР· СЂР°Р·СЂСѓС€РµРЅРёСЏ session stability
  3. РџРѕР»СЊР·РѕРІР°С‚РµР»СЊ РјРѕР¶РµС‚ С‡РµСЃС‚РЅРѕ СЃРєР°Р·Р°С‚СЊ, С‡С‚Рѕ DefGame СѓР¶Рµ РїРѕР»РµР·РµРЅ РєР°Рє Р»РёС‡РЅС‹Р№ tool РґР»СЏ СЃС‚Р°СЂС‹С… РёРіСЂ
**Plans**: TBD

Plans:
- [ ] 06-01: РџСЂРѕРІРµСЃС‚Рё acceptance benchmarks Рё tuning
- [ ] 06-02: Р”РѕРІРµСЃС‚Рё v1 polishing issues, РЅР°Р№РґРµРЅРЅС‹Рµ РІ playtests

## Progress

**Execution Order:**
Phases execute in numeric order: 1 -> 2 -> 3 -> 4 -> 5 -> 5.1 -> 5.1.1 -> 6

| Phase | Plans Complete | Status | Completed |
|-------|----------------|--------|-----------|
| 1. Baseline Capture | 2/2 | Complete   | 2026-03-16 |
| 2. Session Shell | 2/2 | Complete | 2026-03-17 |
| 3. AI Main Path | 2/2 | Complete | 2026-03-17 |
| 4. Adaptive Profiles | 2/2 | Complete | 2026-03-17 |
| 5. Game Compatibility | 2/2 | Awaiting human verification | - |
| 5.1. Game Window Capture for Same-Screen Compare | 1/1 | Complete | 2026-03-17 |
| 5.1.1. Real Accelerator Backend for Ultra9 and RTX 4080M | 2/2 | Complete | 2026-03-18 |
| 6. V1 Acceptance | 0/2 | Not started | - |
